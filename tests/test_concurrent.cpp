#include "janecekvit/storage/resource_wrapper.h"
#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/container.h"
#include "janecekvit/utility/finally.h"

#include <chrono>
#include <fstream>
#include <future>
#include <gtest/gtest.h>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace janecekvit::synchronization;

namespace framework_tests
{
namespace
{
constexpr size_t iteration_count = 500000;

[[nodiscard]] concurrent::map<int, int> prepare_testing_data()
{
	concurrent::map<int, int> container;
	container.exclusive()->emplace(5, 5);

	auto scope = container.exclusive();
	scope->emplace(10, 10);
	scope->emplace(15, 15);

	return container;
}

[[nodiscard]] concurrent::resource_owner<int> prepare_counter()
{
	concurrent::resource_owner<int> container;
	container.exclusive()--;

	auto scope = container.exclusive();
	scope++;
	scope++;

	return container;
}

struct release_probe
{
	release_probe() = default;
	release_probe(const release_probe&) = delete;
	release_probe(release_probe&&) = delete;
	release_probe& operator=(const release_probe&) = delete;
	release_probe& operator=(release_probe&&) = delete;

	~release_probe()
	{
		if (released != nullptr)
			released->set_value();
	}

	std::promise<void>* released = nullptr;
};
} // namespace

class test_concurrent : public ::testing::Test
{
};

TEST_F(test_concurrent, TestContainerAliases)
{
	auto uset = concurrent::unordered_set<int>();
	auto umultiset = concurrent::unordered_multiset<int>();
	auto umap = concurrent::unordered_map<int, int>();
	auto umultimap = concurrent::unordered_multimap<int, int>();
	auto set = concurrent::set<int>();
	auto multiset = concurrent::multiset<int>();
	auto map = concurrent::map<int, int>();
	auto multimap = concurrent::multimap<int, int>();
	auto list = concurrent::list<int>();
	auto vector = concurrent::vector<int>();
	auto stack = concurrent::stack<int>();
	auto queue = concurrent::queue<int>();
	auto functor = concurrent::functor<int()>();

	auto array_owner = concurrent::array<int, 4>();
	auto size = array_owner.exclusive().size();
	ASSERT_EQ(size, 4);
}

TEST_F(test_concurrent, TestExclusiveAccessDirect)
{
	concurrent::unordered_map<int, int> container;
	container.exclusive()->emplace(5, 5);
	ASSERT_EQ(container.exclusive()->at(5), 5);
}

TEST_F(test_concurrent, TestExclusiveAccessScope)
{
	auto container = prepare_testing_data();

	auto scope = container.exclusive();
	ASSERT_EQ(scope->at(5), 5);
	ASSERT_EQ(scope->at(10), 10);
	ASSERT_EQ(scope->at(15), 15);
	ASSERT_THROW(
		{
			std::ignore = scope->at(20);
		},
		std::out_of_range);
}

TEST_F(test_concurrent, TestExclusiveAccessMultipleThreads)
{
	auto&& container = prepare_counter();

	ASSERT_EQ(static_cast<int>(container.exclusive()), 1);
	auto thread1 = std::thread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& writer = container.exclusive();
				writer++;
			}
		});

	auto thread2 = std::thread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& writer = container.exclusive();
				writer++;
			}
		});

	thread1.join();
	thread2.join();
	ASSERT_EQ(static_cast<int>(container.exclusive()), static_cast<int>(iteration_count) * 2 + 1);
}

TEST_F(test_concurrent, TestConcurrentAccessDirect)
{
	auto container = prepare_testing_data();

	ASSERT_EQ(container.concurrent()->at(5), 5);
	ASSERT_EQ(container.concurrent()->at(10), 10);
}

TEST_F(test_concurrent, TestConcurrentAccessScope)
{
	auto container = prepare_testing_data();
	{
		auto scope = container.concurrent();
		auto scope2 = container.concurrent();
		auto scope3 = container.concurrent();

		ASSERT_EQ(scope->at(5), 5);
		ASSERT_EQ(scope->at(10), 10);
		ASSERT_EQ(scope->at(15), 15);
		ASSERT_THROW(
			{
				std::ignore = scope->at(20);
			},
			std::out_of_range);

		ASSERT_EQ(scope2->at(5), 5);
		ASSERT_EQ(scope2->at(10), 10);
		ASSERT_EQ(scope2->at(15), 15);
		ASSERT_THROW(
			{
				std::ignore = scope2->at(20);
			},
			std::out_of_range);
		ASSERT_EQ(scope3->at(5), 5);
		ASSERT_EQ(scope3->at(10), 10);
		ASSERT_EQ(scope3->at(15), 15);
		ASSERT_THROW(
			{
				std::ignore = scope3->at(20);
			},
			std::out_of_range);

		const int result = utility::execute_on_container(container.concurrent().get(), 10, [&](const int& number)
			{
				return number;
			});

		ASSERT_EQ(result, 10);
	}

	{
		auto first_access = container.concurrent();
		ASSERT_EQ(container.concurrent()->at(10), 10);
		auto second_access = container.concurrent();
	}
}

TEST_F(test_concurrent, TestConcurrentAccessMultipleThreads)
{
	auto&& container = prepare_counter();
	ASSERT_EQ(static_cast<int>(container.concurrent()), 1);
	auto thread1 = std::thread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& scope = container.concurrent();
				[[maybe_unused]] int value = scope;
			}
		});

	auto thread2 = std::thread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& scope = container.concurrent();
				[[maybe_unused]] int value = scope;
			}
		});

	thread1.join();
	thread2.join();
	ASSERT_EQ(static_cast<int>(container.concurrent()), 1);
}

TEST_F(test_concurrent, TestIterators)
{
	auto container = prepare_testing_data();
	{
		auto writer = container.exclusive();
		ASSERT_EQ(writer->size(), size_t{ 3 });
		ASSERT_NE(writer->begin(), writer->end());
		writer->emplace(20, 20);
	}

	{
		auto reader = container.concurrent();
		ASSERT_NE(reader->begin(), reader->end());
		ASSERT_EQ(reader->size(), size_t{ 4 });
	}

	{
		auto writer = container.exclusive();
		auto scope_begin = writer->begin();
		scope_begin->second++;
		ASSERT_EQ(scope_begin->second, 6);
	}
}

TEST_F(test_concurrent, TestRangeLoop)
{
	int result = 0;
	auto container = prepare_testing_data();

	for (auto&& item : container.exclusive())
	{
		result += 5;
		ASSERT_EQ(item.first, result);
	}

	result = 0;
	for (auto&& item : container.concurrent())
	{
		result += 5;
		ASSERT_EQ(item.first, result);
	}
}

TEST_F(test_concurrent, TestExclusiveAccessSynchroAsync)
{
	auto container = prepare_testing_data();

	std::promise<void> promise;
	auto future = promise.get_future();

	auto async_task = std::async(std::launch::async, [&]()
		{
			int expected_value = 5;
			for (auto&& item : container.exclusive())
			{
				ASSERT_EQ(item.second, expected_value);
				expected_value += 5;
				item.second += 1;
			}
			promise.set_value();
		});

	ASSERT_EQ(future.wait_for(std::chrono::seconds(10)), std::future_status::ready);

	int expected_value = 6;
	for (auto&& item : container.exclusive())
	{
		ASSERT_EQ(item.second, expected_value);
		expected_value += 5;
		item.second -= 1;
	}

	async_task.get();
}

TEST_F(test_concurrent, TestIndexOperator)
{
	auto container = concurrent::vector<int>();

	{
		auto scope = container.exclusive();
		ASSERT_THROW(
			{
				[[maybe_unused]] auto result = scope->at(20);
			},
			std::out_of_range);

		scope->resize(5);
		scope[0] = 25;
	}

	{
		auto scope = container.concurrent();
		ASSERT_EQ(scope[0], 25);
	}
}

TEST_F(test_concurrent, TestFunctionCallOperator)
{
	auto container = prepare_testing_data();
	{
		auto scope = container.exclusive();
		scope().emplace(30, 30);
		scope().emplace(35, 35);

		ASSERT_EQ(scope[30], 30);
		ASSERT_EQ(scope[35], 35);
	}

	{
		auto scope = container.concurrent();
		auto scope2 = container.concurrent();
		ASSERT_EQ(scope().at(30), 30);
		ASSERT_EQ(scope2().at(35), 35);
	}
}

TEST_F(test_concurrent, TestSwapSemantics)
{
	auto container = prepare_testing_data();

	std::map<int, int> other_container;
	other_container.emplace(30, 30);
	other_container.emplace(35, 35);

	auto scope = container.exclusive();
	scope.swap(other_container);

	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(5);
		},
		std::out_of_range);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(10);
		},
		std::out_of_range);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(15);
		},
		std::out_of_range);
	ASSERT_EQ(scope[30], 30);
	ASSERT_EQ(scope[35], 35);

	ASSERT_EQ(other_container[5], 5);
	ASSERT_EQ(other_container[10], 10);
	ASSERT_EQ(other_container[15], 15);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = other_container.at(30);
		},
		std::out_of_range);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = other_container.at(35);
		},
		std::out_of_range);
}

TEST_F(test_concurrent, SwapOnUnlockedHolderThrows)
{
	auto container = prepare_testing_data();
	std::map<int, int> other_container;

	auto scope = container.exclusive();
	scope.unlock();

	ASSERT_THROW(scope.swap(other_container), std::system_error);
}

TEST_F(test_concurrent, TestMoveSemantics)
{
	auto container = prepare_testing_data();
	auto&& scope = container.exclusive();
	auto other_container = scope.move();

	ASSERT_EQ(scope.size(), 0);
	ASSERT_EQ(other_container[5], 5);
	ASSERT_EQ(other_container[10], 10);
	ASSERT_EQ(other_container[15], 15);
}

TEST_F(test_concurrent, TestSetSemantics)
{
	auto container = prepare_testing_data();

	std::map<int, int> other_container;
	other_container.emplace(30, 30);
	other_container.emplace(35, 35);

	auto scope = container.exclusive();
	scope.set(std::move(other_container));

	ASSERT_EQ(scope[30], 30);
	ASSERT_EQ(scope[35], 35);

	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(5);
		},
		std::out_of_range);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(10);
		},
		std::out_of_range);
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(15);
		},
		std::out_of_range);

	ASSERT_EQ(other_container.size(), 0);
}

TEST_F(test_concurrent, TestGetSemantics)
{
	auto container = prepare_testing_data();
	{
		auto scope = container.exclusive();
		scope.get().emplace(30, 30);
		scope.get().emplace(35, 35);

		ASSERT_EQ(scope[30], 30);
		ASSERT_EQ(scope[35], 35);
	}

	{
		auto scope = container.concurrent();
		auto scope2 = container.concurrent();
		ASSERT_EQ(scope.get().at(30), 30);
		ASSERT_EQ(scope2.get().at(35), 35);
	}
}

TEST_F(test_concurrent, TestUserDefinedConversion)
{
	int call_count = 0;
	auto container = prepare_testing_data();
	auto take_mutable = [&](std::map<int, int>&)
	{
		call_count++;
	};

	auto take_const = [&](const std::map<int, int>&)
	{
		call_count++;
	};

	take_mutable(container.exclusive());
	take_const(container.exclusive());
	static_assert(!std::is_convertible_v<decltype(container.concurrent()), std::map<int, int>&>);
	take_const(container.concurrent());

	ASSERT_EQ(call_count, 3);
}

TEST_F(test_concurrent, TestSynchronisationSemantics)
{
	size_t size = 0;
	std::condition_variable_any condition;
	auto container = prepare_testing_data();
	auto waiter = std::async(std::launch::async, [&size, &condition, &container]()
		{
			container.exclusive().wait(condition);
			container.exclusive().wait(condition, [&size]()
				{
					return ++size == 2;
				});

			container.concurrent().wait(condition);
			container.concurrent().wait(condition, [&size]()
				{
					return ++size == 4;
				});
		});

	for (; waiter.wait_for(std::chrono::seconds(0)) != std::future_status::ready;)
		condition.notify_one();

	waiter.get();
	ASSERT_EQ(size, 4);
}

TEST_F(test_concurrent, TestUnlockSemantics)
{
	auto container = prepare_testing_data();
	{
		auto scope = container.exclusive();
		ASSERT_TRUE(scope().contains(15));
		scope.unlock();

		ASSERT_THROW(
			{
				[[maybe_unused]] auto result = scope->at(15);
			},
			std::system_error);
	}

	auto scope = container.concurrent();
	ASSERT_EQ(scope().at(15), 15);
	scope.unlock();
	ASSERT_THROW(
		{
			[[maybe_unused]] auto result = scope->at(15);
		},
		std::system_error);
	ASSERT_THROW(
		{
			scope.unlock();
		},
		std::system_error);
}

TEST_F(test_concurrent, TestLockSemantics)
{
	auto container = prepare_testing_data();
	{
		auto&& scope = container.exclusive();
		scope->emplace(40, 40);
		ASSERT_EQ(scope().at(40), 40);
		scope.unlock();
		ASSERT_THROW(
			{
				[[maybe_unused]] auto result = scope->at(40);
			},
			std::system_error);
		scope.lock();
		ASSERT_EQ(scope().at(40), 40);
		scope->emplace(222, 222);
		ASSERT_EQ(scope().at(222), 222);

		ASSERT_THROW(
			{
				scope.lock();
			},
			std::system_error);

		scope->emplace(226, 226);
		ASSERT_EQ(scope().at(226), 226);
	}

	{
		auto&& scope = container.concurrent();
		ASSERT_EQ(scope().at(40), 40);
		scope.unlock();

		ASSERT_THROW(
			{
				std::ignore = scope->at(40);
			},
			std::system_error);
		scope.lock();
		ASSERT_EQ(scope().at(40), 40);
		scope.unlock();
		container.exclusive()->emplace(223, 223);

		scope.lock();
		ASSERT_EQ(scope().at(223), 223);
	}
}

TEST_F(test_concurrent, TestReassign)
{
	auto container = prepare_testing_data();
	auto scope(container.exclusive());
	ASSERT_THROW(
		{
			scope.lock();
		},
		std::system_error);

	ASSERT_EQ(scope().at(15), 15);
	scope.unlock();
	ASSERT_THROW(
		{
			scope.unlock();
		},
		std::system_error);

	scope = container.exclusive();
	ASSERT_THROW(
		{
			scope.lock();
		},
		std::system_error);

	ASSERT_EQ(scope().at(15), 15);
	scope.unlock();
	ASSERT_THROW(
		{
			scope.unlock();
		},
		std::system_error);

	auto read_scope(container.concurrent());
	ASSERT_THROW(
		{
			read_scope.lock();
		},
		std::system_error);
	ASSERT_EQ(read_scope().at(15), 15);
	read_scope.unlock();
	ASSERT_THROW(
		{
			read_scope.unlock();
		},
		std::system_error);

	read_scope = container.concurrent();
	ASSERT_THROW(
		{
			read_scope.lock();
		},
		std::system_error);
	ASSERT_EQ(read_scope().at(15), 15);
	read_scope.unlock();
	ASSERT_THROW(
		{
			read_scope.unlock();
		},
		std::system_error);
}

TEST_F(test_concurrent, TestContainerCopy)
{
	{
		concurrent::map<int, int> copied_container;
		int original_value = 0;
		{
			auto container = prepare_testing_data();
			auto&& scope = container.exclusive();
			ASSERT_EQ(scope->at(15), 15);
			original_value = scope->at(15);
			scope.unlock();
			copied_container = container;
		}

		auto scope = copied_container.exclusive();
		ASSERT_EQ(scope->at(15), original_value);

		scope.unlock();
		scope.lock();

		ASSERT_EQ(scope->at(15), original_value);
	}

	{
		concurrent::map<int, int> copied_container;
		int original_value = 0;

		{
			auto container = prepare_testing_data();
			auto scope = container.concurrent();
			ASSERT_EQ(scope->at(15), 15);
			original_value = scope->at(15);
			scope.unlock();
			copied_container = container;
		}

		auto scope = copied_container.concurrent();
		ASSERT_EQ(scope->at(15), original_value);

		scope.unlock();
		scope.lock();

		ASSERT_EQ(scope->at(15), original_value);
	}
}

TEST_F(test_concurrent, CopySharesResourceAndMutex)
{
	auto original = concurrent::vector<int>();
	auto copy = original;
	copy.exclusive()->emplace_back(1);

	ASSERT_EQ(original.concurrent().size(), size_t{ 1 });
	ASSERT_EQ(original.get_mutex(), copy.get_mutex());
}

TEST_F(test_concurrent, SetReachesEveryCopy)
{
	auto original = concurrent::vector<int>();
	auto copy = original;
	original.exclusive().set(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(copy.concurrent().size(), size_t{ 3 });
}

TEST_F(test_concurrent, DestroyingCopyDoesNotWaitForHolderOfOriginal)
{
	concurrent::resource_owner_debug<std::vector<int>> owner;
	auto scope = owner.exclusive();
	{
		[[maybe_unused]] auto copy = owner;
	}

	scope->emplace_back(1);
	ASSERT_EQ(scope.size(), size_t{ 1 });
}

TEST_F(test_concurrent, LastOwnerWaitsForHolderBeforeReleasingResource)
{
	std::promise<void> released;
	auto released_future = released.get_future();
	std::future<void> destroyed;
	auto owner = std::make_unique<concurrent::resource_owner_debug<release_probe>>();
	auto scope = owner->exclusive();
	scope->released = &released;

	destroyed = std::async(std::launch::async, [last_owner = std::move(owner)]() mutable
		{
			last_owner.reset();
		});

	ASSERT_EQ(released_future.wait_for(std::chrono::milliseconds(50)), std::future_status::timeout);
	scope.unlock();
	ASSERT_EQ(released_future.wait_for(std::chrono::seconds(10)), std::future_status::ready);
}

TEST_F(test_concurrent, TestDebugLocksInformation)
{
	concurrent::resource_owner_debug<std::unordered_set<int>> container;
	{
		ASSERT_FALSE(container.get_exclusive_lock_details().has_value());
		{
			[[maybe_unused]] auto&& scope = container.exclusive();
			ASSERT_TRUE(container.get_exclusive_lock_details().has_value());
		}

		ASSERT_FALSE(container.get_exclusive_lock_details().has_value());
		auto&& scope = container.exclusive();
		ASSERT_TRUE(container.get_exclusive_lock_details().has_value());
		scope.unlock();
		ASSERT_FALSE(container.get_exclusive_lock_details().has_value());
		scope.lock();
		ASSERT_TRUE(container.get_exclusive_lock_details().has_value());
	}

	{
		ASSERT_TRUE(container.get_concurrent_lock_details().empty());
		{
			[[maybe_unused]] auto&& first_scope = container.concurrent();
			[[maybe_unused]] auto&& second_scope = container.concurrent();

			ASSERT_EQ(size_t{ 2 }, container.get_concurrent_lock_details().size());
		}

		ASSERT_TRUE(container.get_concurrent_lock_details().empty());
		auto&& scope = container.concurrent();
		ASSERT_FALSE(container.get_concurrent_lock_details().empty());
		scope.unlock();
		ASSERT_TRUE(container.get_concurrent_lock_details().empty());
		scope.lock();
		ASSERT_FALSE(container.get_concurrent_lock_details().empty());
	}
}

TEST_F(test_concurrent, TestDebugConcurrentLoggingCallback)
{
	concurrent::resource_owner_debug<std::vector<int>> container;

	int callback_count = 0;
	std::vector<uint_least32_t> logged_lines;

	const auto clear_callback = utility::make_finally([]()
		{
			lock_tracking_enabled::clear_logging_callback();
		});

	lock_tracking_enabled::set_logging_callback(
		[&callback_count, &logged_lines](const lock_information& info, const void*)
		{
			callback_count++;
			logged_lines.push_back(info.Location.line());
		});

	{
		auto scope = container.exclusive();
		scope->push_back(42);
	}

	ASSERT_EQ(1, callback_count);
	ASSERT_EQ(1, logged_lines.size());
}

TEST_F(test_concurrent, TestDebugConcurrentLoggingCallbackConcurrentAccess)
{
	concurrent::resource_owner_debug<int> container;

	int callback_count = 0;

	const auto clear_callback = utility::make_finally([]()
		{
			lock_tracking_enabled::clear_logging_callback();
		});

	lock_tracking_enabled::set_logging_callback(
		[&callback_count](const lock_information&, const void*)
		{
			callback_count++;
		});

	{
		[[maybe_unused]] auto first_scope = container.concurrent();
		[[maybe_unused]] auto second_scope = container.concurrent();
	}

	ASSERT_EQ(2, callback_count);
}

TEST_F(test_concurrent, TestDebugConcurrentLoggingCallbackWithConvenienceAlias)
{
#if !defined(NDEBUG) && !defined(SYNCHRONIZATION_NO_TRACKING)
	concurrent::deque<int> container;

	int callback_count = 0;

	const auto clear_callback = utility::make_finally([]()
		{
			lock_tracking_enabled::clear_logging_callback();
		});

	lock_tracking_enabled::set_logging_callback(
		[&callback_count](const lock_information&, const void*)
		{
			callback_count++;
		});

	{
		auto scope = container.exclusive();
		scope->push_back(1);
		scope->push_back(2);
	}

	ASSERT_EQ(1, callback_count);
#endif
}

TEST_F(test_concurrent, TestConcurrentLoggingCallbackMixed)
{
	concurrent::resource_owner_debug<std::map<int, int>> container;

	int count = 0;

	const auto clear_callback = utility::make_finally([]()
		{
			lock_tracking_enabled::clear_logging_callback();
		});

	lock_tracking_enabled::set_logging_callback(
		[&count](const lock_information&, const void*)
		{
			count++;
		});

	{
		auto exclusive_scope = container.exclusive();
		exclusive_scope->emplace(1, 100);
	}

	ASSERT_EQ(1, count);

	{
		[[maybe_unused]] auto concurrent_scope = container.concurrent();
	}

	ASSERT_EQ(2, count);
}

TEST_F(test_concurrent, TestResourceTypeTracking)
{
	concurrent::resource_owner_debug<std::unordered_map<int, std::string>> container;

	std::optional<lock_information> captured_exclusive_info;
	std::optional<lock_information> captured_concurrent_info;

	const auto clear_callback = utility::make_finally([]()
		{
			lock_tracking_enabled::clear_logging_callback();
		});

	lock_tracking_enabled::set_logging_callback(
		[&captured_exclusive_info, &captured_concurrent_info](const lock_information& info, const void*)
		{
			if (info.MutexType == typeid(std::shared_mutex))
			{
				if (!captured_exclusive_info.has_value())
				{
					captured_exclusive_info = info;
				}
				else if (!captured_concurrent_info.has_value())
				{
					captured_concurrent_info = info;
				}
			}
		});

	{
		auto scope = container.exclusive();
		scope->emplace(1, "test");
	}

	{
		auto scope = container.concurrent();
		std::ignore = scope->find(1);
	}

	ASSERT_TRUE(captured_exclusive_info.has_value());
	ASSERT_TRUE(captured_exclusive_info->ResourceType.has_value());
	ASSERT_STREQ(
		captured_exclusive_info->ResourceType->name(),
		typeid(std::unordered_map<int, std::string>).name());

	ASSERT_TRUE(captured_concurrent_info.has_value());
	ASSERT_TRUE(captured_concurrent_info->ResourceType.has_value());
	ASSERT_STREQ(
		captured_concurrent_info->ResourceType->name(),
		typeid(std::unordered_map<int, std::string>).name());

	ASSERT_STREQ(
		captured_exclusive_info->MutexType.name(),
		typeid(std::shared_mutex).name());
}

TEST_F(test_concurrent, TestResourceTypeTrackingRuntime)
{
	lock_tracking_runtime::enable_tracking();
	const auto restore_tracking = utility::make_finally([]()
		{
			lock_tracking_runtime::clear_logging_callback();
			lock_tracking_runtime::disable_tracking();
		});

	concurrent::resource_owner_runtime<std::vector<int>> container;

	std::optional<lock_information> captured_info;

	lock_tracking_runtime::set_logging_callback(
		[&captured_info](const lock_information& info, const void*)
		{
			if (!captured_info.has_value())
			{
				captured_info = info;
			}
		});

	{
		auto scope = container.exclusive();
		scope->push_back(42);
	}

	ASSERT_TRUE(captured_info.has_value());
	ASSERT_TRUE(captured_info->ResourceType.has_value());
	ASSERT_STREQ(
		captured_info->ResourceType->name(),
		typeid(std::vector<int>).name());
}

TEST_F(test_concurrent, TestConcurrentReaderIsReadOnly)
{
	auto map = concurrent::map<int, int>();
	map.exclusive()->emplace(1, 10);

	auto vector = concurrent::vector<int>();
	vector.exclusive()->emplace_back(20);

	{
		auto reader = map.concurrent();
		static_assert(std::is_same_v<decltype(reader.begin()), std::map<int, int>::const_iterator>);
		ASSERT_EQ(reader->at(1), 10);
		ASSERT_EQ(reader.size(), size_t{ 1 });
	}

	{
		auto reader = vector.concurrent();
		static_assert(std::is_same_v<decltype(reader[0]), const int&>);
		ASSERT_EQ(reader[0], 20);
	}
}

TEST_F(test_concurrent, TestSetLvalue)
{
	auto container = concurrent::vector<int>();
	const std::vector<int> values{ 1, 2, 3 };
	container.exclusive().set(values);

	ASSERT_EQ(size_t{ 3 }, container.concurrent().size());
}

TEST_F(test_concurrent, LockingMayThrow)
{
	using owner_type = janecekvit::synchronization::concurrent::resource_owner_release<int>;
	const bool exclusive_is_noexcept = noexcept(std::declval<owner_type&>().exclusive());
	const bool concurrent_is_noexcept = noexcept(std::declval<const owner_type&>().concurrent());
	const bool construction_is_noexcept = std::is_nothrow_constructible_v<owner_type, int>;

	ASSERT_FALSE(exclusive_is_noexcept);
	ASSERT_FALSE(concurrent_is_noexcept);
	ASSERT_FALSE(construction_is_noexcept);
}

#if defined(JANECEKVIT_TEST_HOLDER_REFERENCE_OUTLIVES_LOCK)
TEST_F(test_concurrent, HolderReferenceOutlivingLockIsReported)
{
	concurrent::vector<int> container;
	const std::vector<int>& unlocked = container.concurrent();

	ASSERT_TRUE(unlocked.empty());
}
#endif

} // namespace framework_tests
