#include "janecekvit/synchronization/lock_owner.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <future>
#include <gtest/gtest.h>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{

class test_lock_owner : public ::testing::Test
{
protected:
	void TearDown() override
	{
		synchronization::lock_tracking_runtime::clear_logging_callback();
		synchronization::lock_tracking_runtime::disable_tracking();
	}
};

TEST_F(test_lock_owner, exclusive_access)
{
	synchronization::lock_owner_debug<> owner;
	auto lock = owner.exclusive();

	ASSERT_TRUE(lock);
	ASSERT_TRUE(lock.owns_lock());
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());

	lock.unlock();
	ASSERT_FALSE(lock);
	ASSERT_FALSE(lock.owns_lock());
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());

	lock.lock();
	ASSERT_TRUE(lock);
	ASSERT_TRUE(lock.owns_lock());
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_access_mutex)
{
	synchronization::lock_owner_debug<std::mutex> owner;
	auto lock = owner.exclusive();

	ASSERT_TRUE(lock);
	ASSERT_TRUE(lock.owns_lock());
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());

	lock.unlock();
	ASSERT_FALSE(lock);
	ASSERT_FALSE(lock.owns_lock());
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_access_scope)
{
	synchronization::lock_owner_debug<> owner;

	{
		auto lock = owner.exclusive();
		ASSERT_TRUE(lock);
		ASSERT_TRUE(lock.owns_lock());
		ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
	}

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_access_try_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);

	lock.unlock();
	ASSERT_FALSE(lock);

	ASSERT_TRUE(lock.try_lock());
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, exclusive_access_move)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());

	auto moved_lock = std::move(lock);
	ASSERT_FALSE(lock);

	ASSERT_TRUE(moved_lock);
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_access_wait)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);
	bool waited = false;

	lock.wait(condition, [&]
		{
			waited = true;
			return true;
		});

	ASSERT_TRUE(waited);
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, exclusive_access_wait_for)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);

	const auto result = lock.wait_for(condition, std::chrono::microseconds(0));
	ASSERT_EQ(result, std::cv_status::timeout);
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, exclusive_access_double_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);

	ASSERT_THROW(
		{
			lock.lock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, exclusive_access_double_try_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);

	ASSERT_THROW(
		{
			[[maybe_unused]] const bool locked = lock.try_lock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, exclusive_access_double_unlock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock);
	lock.unlock();
	ASSERT_FALSE(lock);

	ASSERT_THROW(
		{
			lock.unlock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, double_lock_reports_resource_deadlock)
{
	synchronization::lock_owner_debug<> owner;
	auto lock = owner.exclusive();
	std::error_code reported;

	try
	{
		lock.lock();
	}
	catch (const std::system_error& error)
	{
		reported = error.code();
	}

	ASSERT_EQ(reported, std::errc::resource_deadlock_would_occur);
}

TEST_F(test_lock_owner, unlock_without_ownership_reports_operation_not_permitted)
{
	synchronization::lock_owner_debug<> owner;
	auto lock = owner.exclusive();
	lock.unlock();
	std::error_code reported;

	try
	{
		lock.unlock();
	}
	catch (const std::system_error& error)
	{
		reported = error.code();
	}

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, concurrent_access)
{
	synchronization::lock_owner_debug<> owner;
	auto lock = owner.concurrent();

	ASSERT_TRUE(lock);
	ASSERT_TRUE(lock.owns_lock());
	ASSERT_EQ(1, owner.get_concurrent_lock_details().size());

	lock.unlock();
	ASSERT_FALSE(lock);
	ASSERT_FALSE(lock.owns_lock());
	ASSERT_EQ(0, owner.get_concurrent_lock_details().size());

	lock.lock();
	ASSERT_TRUE(lock);
	ASSERT_TRUE(lock.owns_lock());
	ASSERT_EQ(1, owner.get_concurrent_lock_details().size());
}

TEST_F(test_lock_owner, concurrent_access_scope)
{
	synchronization::lock_owner_debug<> owner;
	{
		auto lock = owner.concurrent();

		ASSERT_TRUE(lock);
		ASSERT_TRUE(lock.owns_lock());
		ASSERT_EQ(1, owner.get_concurrent_lock_details().size());
	}

	ASSERT_EQ(0, owner.get_concurrent_lock_details().size());
}

TEST_F(test_lock_owner, concurrent_access_try_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);

	lock.unlock();
	ASSERT_FALSE(lock);

	ASSERT_TRUE(lock.try_lock());
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, concurrent_multiple_access)
{
	synchronization::lock_owner_debug<> owner;
	auto first_lock = owner.concurrent();
	auto second_lock = owner.concurrent();

	ASSERT_TRUE(first_lock);
	ASSERT_TRUE(first_lock.owns_lock());
	ASSERT_TRUE(second_lock);
	ASSERT_TRUE(second_lock.owns_lock());

	ASSERT_EQ(2, owner.get_concurrent_lock_details().size());

	first_lock.unlock();
	second_lock.unlock();

	ASSERT_FALSE(first_lock);
	ASSERT_FALSE(first_lock.owns_lock());
	ASSERT_FALSE(second_lock);
	ASSERT_FALSE(second_lock.owns_lock());
	ASSERT_EQ(0, owner.get_concurrent_lock_details().size());
}

TEST_F(test_lock_owner, concurrent_access_move)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);
	ASSERT_EQ(1, owner.get_concurrent_lock_details().size());

	auto moved_lock = std::move(lock);
	ASSERT_FALSE(lock);

	ASSERT_TRUE(moved_lock);
	ASSERT_EQ(1, owner.get_concurrent_lock_details().size());
}

TEST_F(test_lock_owner, concurrent_access_wait)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);
	bool waited = false;

	lock.wait(condition, [&]
		{
			waited = true;
			return true;
		});

	ASSERT_TRUE(waited);
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, concurrent_access_wait_for)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);

	const auto result = lock.wait_for(condition, std::chrono::microseconds(0));
	ASSERT_EQ(result, std::cv_status::timeout);
	ASSERT_TRUE(lock);
}

TEST_F(test_lock_owner, concurrent_access_double_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);

	ASSERT_THROW(
		{
			lock.lock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, concurrent_access_double_try_lock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);

	ASSERT_THROW(
		{
			[[maybe_unused]] const bool locked = lock.try_lock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, concurrent_access_double_unlock)
{
	synchronization::lock_owner_debug<> owner;

	auto lock = owner.concurrent();
	ASSERT_TRUE(lock);
	lock.unlock();
	ASSERT_FALSE(lock);

	ASSERT_THROW(
		{
			lock.unlock();
		},
		std::system_error);
}

TEST_F(test_lock_owner, runtime_policy_enable_disable)
{
	synchronization::lock_owner_runtime<> owner;

	synchronization::lock_tracking_runtime::enable_tracking();

	{
		auto lock = owner.exclusive();
		ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
	}

	{
		auto lock = owner.concurrent();
		ASSERT_EQ(1, owner.get_concurrent_lock_details().size());
	}

	synchronization::lock_tracking_runtime::disable_tracking();

	{
		auto lock = owner.exclusive();
		ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
	}

	{
		auto lock = owner.concurrent();
		ASSERT_EQ(0, owner.get_concurrent_lock_details().size());
	}
}

TEST_F(test_lock_owner, policy_mixing)
{
	synchronization::lock_owner_debug<> debug_owner;
	synchronization::lock_owner_release<> release_owner;
	synchronization::lock_owner_runtime<> runtime_owner;

	{
		auto debug_lock = debug_owner.exclusive();
		auto release_lock = release_owner.exclusive();
		auto runtime_lock = runtime_owner.exclusive();

		ASSERT_TRUE(debug_owner.get_exclusive_lock_details().has_value());
		ASSERT_FALSE(runtime_owner.get_exclusive_lock_details().has_value());
	}

	{
		auto debug_lock = debug_owner.concurrent();
		auto release_lock = release_owner.concurrent();
		auto runtime_lock = runtime_owner.concurrent();

		ASSERT_EQ(1, debug_owner.get_concurrent_lock_details().size());
		ASSERT_EQ(0, runtime_owner.get_concurrent_lock_details().size());
	}
}

TEST_F(test_lock_owner, runtime_policy_default)
{
	synchronization::lock_owner_runtime<> owner;

	{
		auto lock = owner.exclusive();
		ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
	}

	{
		auto lock = owner.concurrent();
		ASSERT_EQ(0, owner.get_concurrent_lock_details().size());
	}
}

TEST_F(test_lock_owner, logging_callback)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	std::vector<std::tuple<std::string, const void*>> logged_events;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&logged_events](const synchronization::lock_information& information, const void* mutex_ptr)
		{
			logged_events.emplace_back(std::string(information.Location.file_name()), mutex_ptr);
		});

	synchronization::lock_owner_runtime<> owner;

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(1, logged_events.size());
	ASSERT_EQ(owner.get_mutex().get(), std::get<1>(logged_events[0]));
}

TEST_F(test_lock_owner, locking_adds_no_mutex_reference)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	std::vector<long> use_counts_during_lock;
	synchronization::lock_owner_runtime<> owner;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&use_counts_during_lock, &owner](const synchronization::lock_information&, const void*)
		{
			use_counts_during_lock.emplace_back(owner.get_mutex().use_count());
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(1, use_counts_during_lock.size());
	ASSERT_EQ(1, use_counts_during_lock[0]);
}

TEST_F(test_lock_owner, logging_callback_concurrent)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	int event_count = 0;
	synchronization::lock_tracking_runtime::set_logging_callback(
		[&event_count](const synchronization::lock_information&, const void*)
		{
			event_count++;
		});

	synchronization::lock_owner_runtime<> owner;

	{
		auto first_lock = owner.concurrent();
		auto second_lock = owner.concurrent();
	}

	ASSERT_EQ(2, event_count);
}

TEST_F(test_lock_owner, logging_callback_try_lock)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	int event_count = 0;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&event_count](const synchronization::lock_information&, const void*)
		{
			event_count++;
		});

	synchronization::lock_owner_runtime<> owner;

	{
		auto lock = owner.exclusive();
		ASSERT_TRUE(lock.owns_lock());
		lock.unlock();
		ASSERT_TRUE(lock.try_lock());

		lock.unlock();
		auto other_lock = owner.exclusive();
		ASSERT_TRUE(other_lock.owns_lock());

		ASSERT_FALSE(lock.try_lock());
	}
	ASSERT_EQ(3, event_count);
}

TEST_F(test_lock_owner, logging_callback_lock_information)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	std::optional<synchronization::lock_information> captured_information;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&captured_information](const synchronization::lock_information& information, const void*)
		{
			if (!captured_information.has_value())
			{
				captured_information = information;
			}
		});

	synchronization::lock_owner_runtime<> owner;
	int test_line = 0;

	{
		test_line = __LINE__ + 1;
		auto lock = owner.exclusive();
	}

	ASSERT_TRUE(captured_information.has_value());
	ASSERT_STREQ(captured_information->Location.file_name(), __FILE__);
	ASSERT_EQ(captured_information->Location.line(), static_cast<std::uint_least32_t>(test_line));
	ASSERT_EQ(captured_information->ThreadId, std::this_thread::get_id());
	ASSERT_STREQ(captured_information->MutexType.name(), typeid(*owner.get_mutex()).name());
	ASSERT_FALSE(captured_information->ResourceType.has_value());
}

TEST_F(test_lock_owner, logging_callback_multiple_mutexes)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	std::vector<const void*> logged_mutexes;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&logged_mutexes](const synchronization::lock_information&, const void* mutex_ptr)
		{
			logged_mutexes.emplace_back(mutex_ptr);
		});

	synchronization::lock_owner_runtime<> first_owner;
	synchronization::lock_owner_runtime<> second_owner;

	{
		auto first_lock = first_owner.exclusive();
		auto second_lock = second_owner.exclusive();
	}

	ASSERT_EQ(2, logged_mutexes.size());
	ASSERT_EQ(first_owner.get_mutex().get(), logged_mutexes[0]);
	ASSERT_EQ(second_owner.get_mutex().get(), logged_mutexes[1]);
	ASSERT_NE(logged_mutexes[0], logged_mutexes[1]);
}

TEST_F(test_lock_owner, logging_callback_disabled_when_no_tracking)
{
	synchronization::lock_tracking_runtime::disable_tracking();

	int callback_count = 0;

	synchronization::lock_tracking_runtime::set_logging_callback(
		[&callback_count](const synchronization::lock_information&, const void*)
		{
			callback_count++;
		});

	synchronization::lock_owner_runtime<> owner;

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(0, callback_count);
}

TEST_F(test_lock_owner, logging_callback_exception_safety)
{
	synchronization::lock_tracking_runtime::enable_tracking();

	synchronization::lock_tracking_runtime::set_logging_callback(
		[](const synchronization::lock_information&, const void*)
		{
			throw std::runtime_error("Callback exception");
		});

	synchronization::lock_owner_runtime<> owner;

	ASSERT_NO_THROW({
		auto lock = owner.exclusive();
	});

	{
		auto lock = owner.exclusive();
		ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
	}
}

TEST_F(test_lock_owner, logging_callback_compile_time_enabled)
{
	int callback_count = 0;
	std::vector<std::uint_least32_t> logged_lines;
	synchronization::lock_owner_debug<> owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_count, &logged_lines](const synchronization::lock_information& information, const void*)
		{
			callback_count++;
			logged_lines.emplace_back(information.Location.line());
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(1, callback_count);
	ASSERT_EQ(1, logged_lines.size());
}

TEST_F(test_lock_owner, logging_callback_shared_between_policies)
{
	int callback_count = 0;
	synchronization::lock_owner_debug<> enabled_owner;
	synchronization::lock_owner_runtime<> runtime_owner;

	synchronization::lock_tracking_runtime::enable_tracking();

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_count](const synchronization::lock_information&, const void*)
		{
			callback_count++;
		});

	{
		auto enabled_lock = enabled_owner.exclusive();
	}

	{
		auto runtime_lock = runtime_owner.exclusive();
	}

	ASSERT_EQ(2, callback_count);
}

TEST_F(test_lock_owner, logging_callback_compile_time_enabled_concurrent)
{
	int callback_count = 0;
	synchronization::lock_owner_debug<> owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_count](const synchronization::lock_information&, const void*)
		{
			callback_count++;
		});

	{
		auto first_lock = owner.concurrent();
		auto second_lock = owner.concurrent();
	}

	ASSERT_EQ(2, callback_count);
}

TEST_F(test_lock_owner, logging_callback_compile_time_enabled_default_logging)
{
	synchronization::lock_owner_debug<> owner;
	synchronization::lock_tracking_enabled::clear_logging_callback();

	ASSERT_NO_THROW({
		auto lock = owner.exclusive();
		ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
	});
}

TEST_F(test_lock_owner, logging_callback_compile_time_enabled_try_lock)
{
	int callback_count = 0;
	synchronization::lock_owner_debug<> owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_count](const synchronization::lock_information&, const void*)
		{
			callback_count++;
		});

	{
		auto lock = owner.exclusive();
		lock.unlock();

		ASSERT_TRUE(lock.try_lock());

		lock.unlock();

		auto other_lock = owner.exclusive();

		ASSERT_FALSE(lock.try_lock());
	}

	ASSERT_EQ(3, callback_count);
}

TEST_F(test_lock_owner, default_lock_owner_alias)
{
	synchronization::lock_owner<> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock.owns_lock());
#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
#elif !defined(SYNCHRONIZATION_NO_TRACKING) && !defined(NDEBUG)
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
#endif
}

TEST_F(test_lock_owner, default_lock_owner_alias_with_mutex)
{
	synchronization::lock_owner<std::mutex> owner;

	auto lock = owner.exclusive();
	ASSERT_TRUE(lock.owns_lock());

#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
#elif !defined(SYNCHRONIZATION_NO_TRACKING) && !defined(NDEBUG)
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
#endif
}

TEST_F(test_lock_owner, lock_owner_alias_type_traits)
{
	using default_owner = synchronization::lock_owner<>;
	using mutex_owner = synchronization::lock_owner<std::mutex>;

#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
	static_assert(std::is_same_v<default_owner, synchronization::lock_owner_runtime<>>);
	static_assert(std::is_same_v<mutex_owner, synchronization::lock_owner_runtime<std::mutex>>);
#elif defined(NDEBUG) || defined(SYNCHRONIZATION_NO_TRACKING)
	static_assert(std::is_same_v<default_owner, synchronization::lock_owner_release<>>);
	static_assert(std::is_same_v<mutex_owner, synchronization::lock_owner_release<std::mutex>>);
#else
	static_assert(std::is_same_v<default_owner, synchronization::lock_owner_debug<>>);
	static_assert(std::is_same_v<mutex_owner, synchronization::lock_owner_debug<std::mutex>>);
#endif

	SUCCEED();
}

TEST_F(test_lock_owner, default_lock_owner_alias_concurrent)
{
	synchronization::lock_owner<> owner;

	auto first_lock = owner.concurrent();
	auto second_lock = owner.concurrent();

	ASSERT_TRUE(first_lock.owns_lock());
	ASSERT_TRUE(second_lock.owns_lock());

#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
	ASSERT_EQ(0, owner.get_concurrent_lock_details().size());
#elif !defined(SYNCHRONIZATION_NO_TRACKING) && !defined(NDEBUG)
	ASSERT_EQ(2, owner.get_concurrent_lock_details().size());
#endif
}

TEST_F(test_lock_owner, default_lock_owner_alias_deduction)
{
	synchronization::lock_owner<> shared_mutex_owner;
	auto shared_mutex_lock = shared_mutex_owner.exclusive();
	ASSERT_TRUE(shared_mutex_lock.owns_lock());

	synchronization::lock_owner<std::mutex> mutex_owner;
	auto mutex_lock = mutex_owner.exclusive();
	ASSERT_TRUE(mutex_lock.owns_lock());
}

TEST_F(test_lock_owner, move_assign_releases_previous_tracking)
{
	synchronization::lock_owner_debug<> first;
	synchronization::lock_owner_debug<> second;
	{
		auto lock = first.concurrent();
		lock = second.concurrent();
		ASSERT_EQ(size_t{ 0 }, first.get_concurrent_lock_details().size());
		ASSERT_EQ(size_t{ 1 }, second.get_concurrent_lock_details().size());
	}

	synchronization::lock_owner_debug<> third;
	synchronization::lock_owner_debug<> fourth;
	auto lock = third.exclusive();
	lock = fourth.exclusive();
	ASSERT_FALSE(third.get_exclusive_lock_details().has_value());
	ASSERT_TRUE(fourth.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_wait_restores_tracking)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;
	bool ready = false;

	auto lock = owner.exclusive();
	auto notifier = std::async(std::launch::async, [&]()
		{
			auto other_lock = owner.exclusive();
			ready = true;
			condition.notify_all();
		});

	lock.wait(condition, [&]()
		{
			return ready;
		});
	notifier.get();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(std::this_thread::get_id(), details->ThreadId);
}

TEST_F(test_lock_owner, lock_details_read_while_locking)
{
	synchronization::lock_owner_debug<> owner;
	std::atomic<bool> stop = false;
	auto lock_in_loop = [&](bool exclusive)
	{
		while (!stop)
		{
			if (exclusive)
				auto lock = owner.exclusive();
			else
				auto lock = owner.concurrent();
		}
	};

	auto first_reader = std::async(std::launch::async, lock_in_loop, false);
	auto second_reader = std::async(std::launch::async, lock_in_loop, false);
	auto writer = std::async(std::launch::async, lock_in_loop, true);

	for (int i = 0; i < 20000; i++)
	{
		std::ignore = owner.get_concurrent_lock_details();
		std::ignore = owner.get_exclusive_lock_details();
	}

	stop = true;
	first_reader.get();
	second_reader.get();
	writer.get();
}

TEST_F(test_lock_owner, wait_does_not_move_lvalue_predicate)
{
	synchronization::lock_owner_debug<> owner;
	std::condition_variable_any condition;
	std::string expected = "predicate state that does not fit into small string buffer";
	auto predicate = [expected]()
	{
		return !expected.empty();
	};

	auto lock = owner.exclusive();
	lock.wait(condition, predicate);
	ASSERT_TRUE(predicate());
}

TEST_F(test_lock_owner, lock_holder_converts_to_bool_only_explicitly)
{
	using exclusive_holder_type = decltype(std::declval<synchronization::lock_owner_debug<>&>().exclusive());
	using concurrent_holder_type = decltype(std::declval<synchronization::lock_owner_debug<>&>().concurrent());

	constexpr bool exclusive_converts_implicitly = std::is_convertible_v<exclusive_holder_type, bool>;
	constexpr bool concurrent_converts_implicitly = std::is_convertible_v<concurrent_holder_type, bool>;

	ASSERT_FALSE(exclusive_converts_implicitly);
	ASSERT_FALSE(concurrent_converts_implicitly);
}

TEST_F(test_lock_owner, callback_locking_tracked_owner_is_not_reentered)
{
	int callback_calls = 0;
	synchronization::lock_owner_debug<> locked_by_callback;
	synchronization::lock_owner_debug<> owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_calls, &locked_by_callback](const synchronization::lock_information&, const void*)
		{
			++callback_calls;
			if (callback_calls > 1)
				return;

			auto nested_lock = locked_by_callback.exclusive();
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(1, callback_calls);
}

TEST_F(test_lock_owner, lock_is_not_blocked_while_callback_is_being_cleared)
{
	std::promise<void> callback_entered;
	std::promise<void> callback_release;
	std::atomic<bool> first_call = true;
	synchronization::lock_owner_debug<> reporting_owner;
	synchronization::lock_owner_debug<> other_owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_entered, &first_call, released = callback_release.get_future().share()](const synchronization::lock_information&, const void*)
		{
			if (!first_call.exchange(false))
				return;

			callback_entered.set_value();
			released.wait();
		});

	auto reporting = std::async(std::launch::async, [&reporting_owner]()
		{
			auto lock = reporting_owner.exclusive();
		});
	const auto entered = callback_entered.get_future().wait_for(std::chrono::seconds(10));

	auto clearing = std::async(std::launch::async, []()
		{
			synchronization::lock_tracking_enabled::clear_logging_callback();
		});
	const auto cleared = clearing.wait_for(std::chrono::milliseconds(50));

	auto locking = std::async(std::launch::async, [&other_owner]()
		{
			auto lock = other_owner.exclusive();
		});
	const auto locked = locking.wait_for(std::chrono::seconds(10));
	callback_release.set_value();

	ASSERT_EQ(std::future_status::ready, entered);
	ASSERT_EQ(std::future_status::timeout, cleared);
	ASSERT_EQ(std::future_status::ready, locked);
}

TEST_F(test_lock_owner, locking_may_throw)
{
	const bool exclusive_is_noexcept = noexcept(std::declval<janecekvit::synchronization::lock_owner_release<>&>().exclusive());
	const bool concurrent_is_noexcept = noexcept(std::declval<const janecekvit::synchronization::lock_owner_release<>&>().concurrent());
	const bool tracked_exclusive_is_noexcept = noexcept(std::declval<janecekvit::synchronization::lock_owner_debug<>&>().exclusive());
	const bool lock_details_are_noexcept = noexcept(std::declval<const janecekvit::synchronization::lock_owner_debug<>&>().get_concurrent_lock_details());

	ASSERT_FALSE(exclusive_is_noexcept);
	ASSERT_FALSE(concurrent_is_noexcept);
	ASSERT_FALSE(tracked_exclusive_is_noexcept);
	ASSERT_FALSE(lock_details_are_noexcept);
}

} // namespace
} // namespace framework_tests
