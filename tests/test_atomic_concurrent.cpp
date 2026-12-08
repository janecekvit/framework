#include "janecekvit/storage/resource_wrapper.h"
#include "janecekvit/synchronization/atomic_concurrent.h"
#include "janecekvit/utility/container.h"

#include <exception>
#include <fstream>
#include <future>
#include <gtest/gtest.h>
#include <iostream>
#include <string>
#include <thread>

#if defined(__experimental)

using namespace janecekvit;
using namespace janecekvit::synchronization;

namespace framework_tests
{
namespace
{
constexpr size_t iteration_count = 500000;

[[nodiscard]] std::unique_ptr<atomic_concurrent::unordered_map<int, int>> prepare_testing_data()
{
	auto container = std::make_unique<atomic_concurrent::unordered_map<int, int>>();
	container->writer()->emplace(5, 5);

	auto scope = container->writer();
	scope->emplace(10, 10);
	scope->emplace(15, 15);

	return container;
}

[[nodiscard]] std::unique_ptr<atomic_concurrent::resource_owner<int>> prepare_counter()
{
	auto container = std::make_unique<atomic_concurrent::resource_owner<int>>();
	container->writer()--;

	auto scope = container->writer();
	scope++;
	scope++;

	return container;
}
} // namespace

class test_atomic_concurrent : public ::testing::Test
{
};

TEST_F(test_atomic_concurrent, TestContainerAliases)
{
	auto uset = atomic_concurrent::unordered_set<int>();
	auto umultiset = atomic_concurrent::unordered_multiset<int>();
	auto umap = atomic_concurrent::unordered_map<int, int>();
	auto umultimap = atomic_concurrent::unordered_multimap<int, int>();
	auto set = atomic_concurrent::set<int>();
	auto multiset = atomic_concurrent::multiset<int>();
	auto map = atomic_concurrent::map<int, int>();
	auto multimap = atomic_concurrent::multimap<int, int>();
	auto list = atomic_concurrent::list<int>();
	auto vector = atomic_concurrent::vector<int>();
	auto stack = atomic_concurrent::stack<int>();
	auto queue = atomic_concurrent::queue<int>();
	auto functor = atomic_concurrent::functor<int()>();

	atomic_concurrent::resource_owner<std::array<int, 4>> array_owner;
	auto size = array_owner.writer().size();
	ASSERT_EQ(size, 4);
}

TEST_F(test_atomic_concurrent, TestWriterAccessDirect)
{
	atomic_concurrent::unordered_map<int, int> container;
	container.writer()->emplace(5, 5);
	ASSERT_EQ(container.writer()->at(5), 5);
}

TEST_F(test_atomic_concurrent, TestWriterAccessScope)
{
	auto&& container = prepare_testing_data();

	{
		ASSERT_TRUE(container->is_writer_free());

		auto optional_scope = container->try_to_acquire_writer();
		ASSERT_TRUE(optional_scope.has_value());

		ASSERT_FALSE(container->is_writer_free());

		auto scope = std::move(optional_scope.value());
		scope[5] = 10;
		scope[10] = 15;
		scope[15] = 20;
	}

	auto scope = container->writer();

	ASSERT_EQ(scope->at(5), 10);
	ASSERT_EQ(scope->at(10), 15);
	ASSERT_EQ(scope->at(15), 20);
	ASSERT_THROW(
		{
			std::ignore = scope->at(20);
		},
		std::out_of_range);
}

TEST_F(test_atomic_concurrent, TestWriterAccessMultipleThreads)
{
	auto&& container = prepare_counter();
	ASSERT_EQ(static_cast<int>(container->writer()), 1);
	auto thread1 = std::jthread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& writer = container->writer();
				writer++;
			}
		});

	auto thread2 = std::jthread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& writer = container->writer();
				writer++;
			}
		});

	thread1.join();
	thread2.join();
	ASSERT_EQ(static_cast<int>(iteration_count) * 2 + 1, static_cast<int>(container->writer()));
}

TEST_F(test_atomic_concurrent, TestReaderAccessDirect)
{
	auto&& container = prepare_testing_data();

	ASSERT_EQ(container->reader()->at(5), 5);
	ASSERT_EQ(container->reader()->at(10), 10);
}

TEST_F(test_atomic_concurrent, TestReaderAccessScope)
{
	auto&& container = prepare_testing_data();
	{
		auto scope = container->reader();
		auto scope2 = container->reader();
		auto scope3 = container->reader();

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

		const int result = utility::execute_on_container(container->reader().get(), 10, [&](const int& number)
			{
				return number;
			});

		ASSERT_EQ(result, 10);
	}

	{
		auto first_access = container->reader();
		ASSERT_EQ(container->reader()->at(10), 10);
		auto second_access = container->reader();
	}
}

TEST_F(test_atomic_concurrent, TestReaderAccessMultipleThreads)
{
	auto&& container = prepare_counter();
	ASSERT_EQ(static_cast<int>(container->reader()), 1);
	auto thread1 = std::jthread([&]()
		{
			for (size_t i = 0; i < iteration_count; i++)
			{
				auto&& reader = container->reader();
				[[maybe_unused]] int value = reader;
			}
		});

	auto thread2 = std::jthread([&]()
		{
			[[maybe_unused]] auto&& outer_reader = container->reader();
			for (size_t i = 0; i < iteration_count; i++)
			{
				[[maybe_unused]] auto&& reader = container->reader();
			}
		});

	thread1.join();
	thread2.join();
	ASSERT_EQ(static_cast<int>(container->reader()), 1);
}

TEST_F(test_atomic_concurrent, TestIterators)
{
	auto&& container = prepare_testing_data();
	auto begin = container->writer()->begin();
	auto end = container->writer()->end();
	auto size = container->writer()->size();

	ASSERT_EQ(size, 3);
	ASSERT_NE(begin, end);
	container->writer()->emplace(20, 20);

	auto const_begin = container->reader()->begin();
	auto const_end = container->reader()->end();
	size = container->reader()->size();
	ASSERT_NE(const_begin, const_end);
	ASSERT_EQ(size, 4);

	{
		auto scope_begin = container->writer()->begin();
		scope_begin->second++;
		ASSERT_EQ(scope_begin->second, 6);
	}
}

TEST_F(test_atomic_concurrent, TestRangeLoop)
{
	int result = 0;
	auto&& container = prepare_testing_data();

	for (auto&& item : container->writer())
	{
		result += 5;
		ASSERT_EQ(item.first, result);
	}

	result = 0;
	for (auto&& item : container->reader())
	{
		result += 5;
		ASSERT_EQ(item.first, result);
	}
}

TEST_F(test_atomic_concurrent, TestWriterAccessSynchroAsync)
{
	auto&& container = prepare_testing_data();

	std::promise<void> promise;
	auto future = promise.get_future();

	auto async_task = std::async(std::launch::async, [&]()
		{
			int expected_value = 5;
			for (auto&& item : container->writer())
			{
				ASSERT_EQ(item.second, expected_value);
				expected_value += 5;
				item.second += 1;
			}
			promise.set_value();
		});

	ASSERT_EQ(future.wait_for(std::chrono::seconds(10)), std::future_status::ready);

	int expected_value = 6;
	for (auto&& item : container->writer())
	{
		ASSERT_EQ(item.second, expected_value);
		expected_value += 5;
		item.second -= 1;
	}

	async_task.get();
}

TEST_F(test_atomic_concurrent, TestIndexOperator)
{
	auto&& container = atomic_concurrent::vector<int>();

	{
		auto scope = container.writer();
		ASSERT_THROW(
			{
				[[maybe_unused]] auto result = scope->at(20);
			},
			std::out_of_range);

		scope->resize(5);
		scope[0] = 25;
	}

	{
		auto scope = container.reader();
		ASSERT_EQ(scope[0], 25);
	}
}

TEST_F(test_atomic_concurrent, TestFunctionCallOperator)
{
	auto&& container = prepare_testing_data();
	{
		auto scope = container->writer();
		scope().emplace(30, 30);
		scope().emplace(35, 35);

		ASSERT_EQ(scope[30], 30);
		ASSERT_EQ(scope[35], 35);
	}

	{
		auto scope = container->reader();
		auto scope2 = container->reader();
		ASSERT_EQ(scope().at(30), 30);
		ASSERT_EQ(scope2().at(35), 35);
	}
}

TEST_F(test_atomic_concurrent, TestSwapSemantics)
{
	auto&& container = prepare_testing_data();

	std::unordered_map<int, int> other_container;
	other_container.emplace(30, 30);
	other_container.emplace(35, 35);

	auto scope = container->writer();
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

TEST_F(test_atomic_concurrent, TestMoveSemantics)
{
	auto&& container = prepare_testing_data();
	auto&& scope = container->writer();
	auto other_container = scope.move();

	ASSERT_EQ(scope.size(), 0);
	ASSERT_EQ(other_container[5], 5);
	ASSERT_EQ(other_container[10], 10);
	ASSERT_EQ(other_container[15], 15);
}

TEST_F(test_atomic_concurrent, TestSetSemantics)
{
	auto&& container = prepare_testing_data();

	std::unordered_map<int, int> other_container;
	other_container.emplace(30, 30);
	other_container.emplace(35, 35);

	auto scope = container->writer();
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

TEST_F(test_atomic_concurrent, TestGetSemantics)
{
	auto&& container = prepare_testing_data();
	{
		auto scope = container->writer();
		scope.get().emplace(30, 30);
		scope.get().emplace(35, 35);

		ASSERT_EQ(scope[30], 30);
		ASSERT_EQ(scope[35], 35);
	}

	{
		auto scope = container->reader();
		auto scope2 = container->reader();
		ASSERT_EQ(scope.get().at(30), 30);
		ASSERT_EQ(scope2.get().at(35), 35);
	}
}

TEST_F(test_atomic_concurrent, TestUserDefinedConversion)
{
	int call_count = 0;
	auto&& container = prepare_testing_data();
	auto take_mutable = [&](std::unordered_map<int, int>&)
	{
		call_count++;
	};

	auto take_const = [&](const std::unordered_map<int, int>&)
	{
		call_count++;
	};

	take_mutable(container->writer());
	take_const(container->writer());
	static_assert(!std::is_convertible_v<decltype(container->reader()), std::unordered_map<int, int>&>);
	take_const(container->reader());

	ASSERT_EQ(call_count, 3);
}

TEST_F(test_atomic_concurrent, TestFunctor)
{
	int call_count = 0;
	atomic_concurrent::functor<void()> counting_functor = std::function<void()>([&]()
		{
			call_count++;
		});

	counting_functor.writer().get()();
	counting_functor.writer().get()();
	counting_functor.reader().get()();

	ASSERT_EQ(3, call_count);
}

TEST_F(test_atomic_concurrent, TestConcurrentConstraints)
{
	atomic_concurrent::list<int> numbers = std::list<int>{
		1,
		2,
		3,
		4,
		5
	};
}

TEST_F(test_atomic_concurrent, FetchAdd)
{
	constexpr size_t loop_count = 500000;
	auto&& counter = std::atomic<size_t>(0);
	auto thread1 = std::jthread([&]()
		{
			for (size_t i = 0; i < loop_count; i++)
				counter++;
		});

	auto thread2 = std::jthread([&]()
		{
			for (size_t i = 0; i < loop_count; i++)
				counter++;
		});
	thread1.join();
	thread2.join();
	ASSERT_EQ(loop_count * 2, counter.load());
}

} // namespace framework_tests

#endif
