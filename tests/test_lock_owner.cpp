#include "janecekvit/synchronization/lock_owner.h"

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <future>
#include <gtest/gtest.h>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <source_location>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace std::chrono_literals;

namespace framework_tests
{
namespace
{
using debug_owner = synchronization::lock_owner_debug<>;
using runtime_owner = synchronization::lock_owner_runtime<>;
using release_owner = synchronization::lock_owner_release<>;

using tracked_exclusive_holder = synchronization::exclusive_lock_holder<std::shared_mutex, synchronization::lock_tracking_enabled>;
using tracked_concurrent_holder = synchronization::concurrent_lock_holder<std::shared_mutex, synchronization::lock_tracking_enabled>;

constexpr auto wait_timeout = 10s;

template <class _Owner>
concept records_exclusive_holder = requires(const _Owner& owner) { owner.get_exclusive_lock_details(); };

template <class _Owner>
concept records_concurrent_holders = requires(const _Owner& owner) { owner.get_concurrent_lock_details(); };

template <class _Owner>
concept hands_out_concurrent_holder = requires(const _Owner& owner) { owner.concurrent(); };

template <class _Holder, class _Condition>
concept waits_on = requires(_Holder& holder, _Condition& condition) { holder.wait(condition); };

template <class _Holder, class _Condition>
concept waits_with_predicate_on = requires(_Holder& holder, _Condition& condition, bool (*predicate)()) { holder.wait(condition, predicate); };

template <class _Holder, class _Condition>
concept waits_for_time_on = requires(_Holder& holder, _Condition& condition) { holder.wait_for(condition, 1s); };

template <class _Holder, class _Condition>
concept waits_for_time_with_predicate_on = requires(_Holder& holder, _Condition& condition, bool (*predicate)()) { holder.wait_for(condition, 1s, predicate); };

template <class _Result>
[[nodiscard]] bool finishes_in_time(const std::future<_Result>& task)
{
	return task.wait_for(wait_timeout) == std::future_status::ready;
}

template <std::invocable _Action>
[[nodiscard]] std::error_code error_reported_by(_Action&& action)
{
	try
	{
		std::invoke(action);
	}
	catch (const std::system_error& error)
	{
		return error.code();
	}

	return {};
}

[[nodiscard]] bool lies_between(std::chrono::system_clock::time_point moment, std::chrono::system_clock::time_point earliest, std::chrono::system_clock::time_point latest)
{
	return earliest <= moment && moment <= latest;
}

template <class _Mutex>
[[nodiscard]] bool is_free(_Mutex& mutex)
{
	return std::async(std::launch::async, [&mutex]()
		{
			const std::unique_lock probe(mutex, std::try_to_lock);
			return probe.owns_lock();
		})
		.get();
}

enum class access
{
	exclusive,
	concurrent
};

template <class _Owner>
class [[nodiscard]] held_by_another_thread
{
public:
	held_by_another_thread(_Owner& owner, access mode)
	{
		auto locked = _locked.get_future();
		_holder = std::async(std::launch::async, [this, &owner, mode, released = _release.get_future()]()
			{
				if (mode == access::exclusive)
				{
					auto lock = owner.exclusive();
					_hold(released);
				}
				else
				{
					auto lock = owner.concurrent();
					_hold(released);
				}
			});
		_thread = locked.get();
	}

	held_by_another_thread(const held_by_another_thread&) = delete;
	held_by_another_thread(held_by_another_thread&&) = delete;
	held_by_another_thread& operator=(const held_by_another_thread&) = delete;
	held_by_another_thread& operator=(held_by_another_thread&&) = delete;

	~held_by_another_thread()
	{
		_release.set_value();
	}

	[[nodiscard]] std::thread::id thread() const noexcept
	{
		return _thread;
	}

private:
	void _hold(const std::future<void>& released)
	{
		_locked.set_value(std::this_thread::get_id());
		released.wait();
	}

	std::promise<std::thread::id> _locked;
	std::promise<void> _release;
	std::future<void> _holder;
	std::thread::id _thread;
};

#if defined(JANECEKVIT_HAS_JTHREAD)
template <class _Holder, class _Condition>
concept waits_with_stop_token = requires(const _Holder& holder, _Condition& condition, std::stop_token token) {
	holder.wait(condition, token, std::true_type{});
	holder.wait_for(condition, token, std::chrono::seconds(1), std::true_type{});
};
#endif

struct locking_static
{
	~locking_static()
	{
		owner.exclusive().unlock();
	}

	debug_owner owner;
};

struct destruction_flag
{
	~destruction_flag()
	{
		destroyed = true;
	}

	static inline bool destroyed = false;
};

[[noreturn]] void lock_in_static_destructor()
{
	static const locking_static locked_at_exit;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[flag = std::make_shared<destruction_flag>()](const synchronization::lock_information&, const void*)
		{
			if (destruction_flag::destroyed)
				std::_Exit(3);
		});
	std::exit(0);
}

class test_lock_owner : public ::testing::Test
{
protected:
	void TearDown() override
	{
		synchronization::lock_tracking_runtime::clear_logging_callback();
		synchronization::lock_tracking_runtime::disable_tracking();
	}
};

TEST_F(test_lock_owner, exclusive_holder_owns_lock_until_unlocked)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	const bool owned_after_creation = lock.owns_lock();

	lock.unlock();

	ASSERT_TRUE(owned_after_creation);
	ASSERT_FALSE(lock.owns_lock());
}

TEST_F(test_lock_owner, concurrent_holder_owns_lock_until_unlocked)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	const bool owned_after_creation = lock.owns_lock();

	lock.unlock();

	ASSERT_TRUE(owned_after_creation);
	ASSERT_FALSE(lock.owns_lock());
}

TEST_F(test_lock_owner, exclusive_holder_keeps_others_out_until_unlocked)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	const bool free_while_held = is_free(*owner.get_mutex());

	lock.unlock();

	ASSERT_FALSE(free_while_held);
	ASSERT_TRUE(is_free(*owner.get_mutex()));
}

TEST_F(test_lock_owner, concurrent_holders_share_lock)
{
	debug_owner owner;
	const held_by_another_thread other_reader(owner, access::concurrent);

	auto lock = owner.concurrent();

	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, unlocked_exclusive_holder_locks_again)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();

	lock.lock();

	ASSERT_TRUE(lock.owns_lock());
	ASSERT_FALSE(is_free(*owner.get_mutex()));
}

TEST_F(test_lock_owner, unlocked_concurrent_holder_locks_again)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	lock.unlock();

	lock.lock();

	ASSERT_TRUE(lock.owns_lock());
	ASSERT_FALSE(is_free(*owner.get_mutex()));
}

TEST_F(test_lock_owner, try_lock_takes_free_mutex)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();

	const bool locked = lock.try_lock();

	ASSERT_TRUE(locked);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, try_lock_fails_while_another_holder_owns_mutex)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	const held_by_another_thread other_holder(owner, access::exclusive);

	const bool locked = lock.try_lock();

	ASSERT_FALSE(locked);
	ASSERT_FALSE(lock.owns_lock());
}

TEST_F(test_lock_owner, concurrent_try_lock_takes_mutex_shared_with_another_reader)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	lock.unlock();
	const held_by_another_thread other_reader(owner, access::concurrent);

	const bool locked = lock.try_lock();

	ASSERT_TRUE(locked);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, moved_exclusive_holder_takes_over_lock)
{
	debug_owner owner;
	auto lock = owner.exclusive();

	auto moved_lock = std::move(lock);

	ASSERT_FALSE(lock.owns_lock());
	ASSERT_TRUE(moved_lock.owns_lock());
}

TEST_F(test_lock_owner, moved_concurrent_holder_takes_over_lock)
{
	debug_owner owner;
	auto lock = owner.concurrent();

	auto moved_lock = std::move(lock);

	ASSERT_FALSE(lock.owns_lock());
	ASSERT_TRUE(moved_lock.owns_lock());
}

TEST_F(test_lock_owner, move_assignment_releases_lock_of_assigned_exclusive_holder)
{
	debug_owner first;
	debug_owner second;
	auto lock = first.exclusive();

	lock = second.exclusive();

	ASSERT_TRUE(is_free(*first.get_mutex()));
	ASSERT_FALSE(is_free(*second.get_mutex()));
}

TEST_F(test_lock_owner, move_assignment_releases_lock_of_assigned_concurrent_holder)
{
	debug_owner first;
	debug_owner second;
	auto lock = first.concurrent();

	lock = second.concurrent();

	ASSERT_TRUE(is_free(*first.get_mutex()));
	ASSERT_FALSE(is_free(*second.get_mutex()));
}

TEST_F(test_lock_owner, exclusive_holder_assigned_to_itself_is_forgotten_when_unlocked)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	auto& same_lock = lock;

	lock = std::move(same_lock);
	lock.unlock();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, concurrent_holder_assigned_to_itself_is_forgotten_when_unlocked)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	auto& same_lock = lock;

	lock = std::move(same_lock);
	lock.unlock();

	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, lock_of_owned_exclusive_holder_reports_resource_deadlock)
{
	debug_owner owner;
	auto lock = owner.exclusive();

	const auto reported = error_reported_by([&lock]()
		{
			lock.lock();
		});

	ASSERT_EQ(reported, std::errc::resource_deadlock_would_occur);
}

TEST_F(test_lock_owner, try_lock_of_owned_exclusive_holder_reports_resource_deadlock)
{
	debug_owner owner;
	auto lock = owner.exclusive();

	const auto reported = error_reported_by([&lock]()
		{
			std::ignore = lock.try_lock();
		});

	ASSERT_EQ(reported, std::errc::resource_deadlock_would_occur);
}

TEST_F(test_lock_owner, unlock_of_unlocked_exclusive_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock]()
		{
			lock.unlock();
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, lock_of_owned_concurrent_holder_reports_resource_deadlock)
{
	debug_owner owner;
	auto lock = owner.concurrent();

	const auto reported = error_reported_by([&lock]()
		{
			lock.lock();
		});

	ASSERT_EQ(reported, std::errc::resource_deadlock_would_occur);
}

TEST_F(test_lock_owner, try_lock_of_owned_concurrent_holder_reports_resource_deadlock)
{
	debug_owner owner;
	auto lock = owner.concurrent();

	const auto reported = error_reported_by([&lock]()
		{
			std::ignore = lock.try_lock();
		});

	ASSERT_EQ(reported, std::errc::resource_deadlock_would_occur);
}

TEST_F(test_lock_owner, unlock_of_unlocked_concurrent_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	lock.unlock();

	const auto reported = error_reported_by([&lock]()
		{
			lock.unlock();
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, wait_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			lock.wait(condition, []()
				{
					return true;
				});
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, timed_wait_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			std::ignore = lock.wait_for(condition, 0ms, []()
				{
					return true;
				});
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, wait_without_predicate_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			lock.wait(condition);
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, timed_wait_without_predicate_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			std::ignore = lock.wait_for(condition, 0ms);
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, exclusive_holder_is_recorded_while_it_owns_lock)
{
	debug_owner owner;
	const bool recorded_before_lock = owner.get_exclusive_lock_details().has_value();

	auto lock = owner.exclusive();

	ASSERT_FALSE(recorded_before_lock);
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, destroyed_exclusive_holder_is_no_longer_recorded)
{
	debug_owner owner;

	{
		auto lock = owner.exclusive();
	}

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, unlocked_exclusive_holder_is_no_longer_recorded)
{
	debug_owner owner;
	auto lock = owner.exclusive();

	lock.unlock();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, exclusive_holder_locked_again_is_recorded_with_call_site_of_lock)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto locked_at_line = std::source_location::current().line() + 1;
	lock.lock();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->Location.line(), locked_at_line);
}

TEST_F(test_lock_owner, exclusive_holder_locked_again_by_try_lock_is_recorded)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();

	std::ignore = lock.try_lock();

	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, failed_try_lock_leaves_details_of_owning_holder)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	const held_by_another_thread other_holder(owner, access::exclusive);

	std::ignore = lock.try_lock();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ThreadId, other_holder.thread());
}

TEST_F(test_lock_owner, details_follow_moved_exclusive_holder)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	bool recorded_after_move = false;

	{
		auto moved_lock = std::move(lock);
		recorded_after_move = owner.get_exclusive_lock_details().has_value();
	}

	ASSERT_TRUE(recorded_after_move);
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, details_follow_move_assigned_exclusive_holder)
{
	debug_owner first;
	debug_owner second;
	bool first_recorded_after_assignment = true;
	bool second_recorded_after_assignment = false;

	{
		auto lock = first.exclusive();
		lock = second.exclusive();
		first_recorded_after_assignment = first.get_exclusive_lock_details().has_value();
		second_recorded_after_assignment = second.get_exclusive_lock_details().has_value();
	}

	ASSERT_FALSE(first_recorded_after_assignment);
	ASSERT_TRUE(second_recorded_after_assignment);
	ASSERT_FALSE(second.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, moved_exclusive_holder_locked_again_keeps_resource_type)
{
	debug_owner owner;
	tracked_exclusive_holder lock(owner, std::source_location::current(), typeid(int));
	auto moved_lock = std::move(lock);
	moved_lock.unlock();

	moved_lock.lock();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ResourceType, std::optional(std::type_index(typeid(int))));
}

TEST_F(test_lock_owner, move_assigned_exclusive_holder_locked_again_has_resource_type_of_its_source)
{
	debug_owner first;
	debug_owner second;
	tracked_exclusive_holder lock(first, std::source_location::current());
	lock = tracked_exclusive_holder(second, std::source_location::current(), typeid(int));
	lock.unlock();

	lock.lock();

	const auto details = second.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ResourceType, std::optional(std::type_index(typeid(int))));
}

TEST_F(test_lock_owner, exclusive_details_describe_acquisition)
{
	debug_owner owner;
	const auto before = std::chrono::system_clock::now();

	const auto locked_at_line = std::source_location::current().line() + 1;
	auto lock = owner.exclusive();

	const auto after = std::chrono::system_clock::now();
	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_STREQ(details->Location.file_name(), std::source_location::current().file_name());
	ASSERT_EQ(details->Location.line(), locked_at_line);
	ASSERT_EQ(details->ThreadId, std::this_thread::get_id());
	ASSERT_EQ(details->MutexType, std::type_index(typeid(std::shared_mutex)));
	ASSERT_TRUE(lies_between(details->AcquiredAt, before, after));
	ASSERT_FALSE(details->ResourceType.has_value());
}

TEST_F(test_lock_owner, each_concurrent_holder_is_recorded)
{
	debug_owner owner;

	auto lock = owner.concurrent();
	const held_by_another_thread other_reader(owner, access::concurrent);

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 2 });
}

TEST_F(test_lock_owner, destroyed_concurrent_holder_is_no_longer_recorded)
{
	debug_owner owner;

	{
		auto lock = owner.concurrent();
	}

	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, unlocked_concurrent_holder_is_no_longer_recorded)
{
	debug_owner owner;
	auto lock = owner.concurrent();

	lock.unlock();

	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, concurrent_holder_locked_again_is_recorded)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	lock.unlock();

	lock.lock();

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 1 });
}

TEST_F(test_lock_owner, concurrent_holder_locked_again_by_try_lock_is_recorded)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	lock.unlock();

	std::ignore = lock.try_lock();

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 1 });
}

TEST_F(test_lock_owner, details_follow_moved_concurrent_holder)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	size_t recorded_after_move = 0;

	{
		auto moved_lock = std::move(lock);
		recorded_after_move = owner.get_concurrent_lock_details().size();
	}

	ASSERT_EQ(recorded_after_move, size_t{ 1 });
	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, details_follow_move_assigned_concurrent_holder)
{
	debug_owner first;
	debug_owner second;
	size_t first_recorded_after_assignment = 1;
	size_t second_recorded_after_assignment = 0;

	{
		auto lock = first.concurrent();
		auto other_lock = second.concurrent();
		lock = std::move(other_lock);
		first_recorded_after_assignment = first.get_concurrent_lock_details().size();
		second_recorded_after_assignment = second.get_concurrent_lock_details().size();
		lock.unlock();
	}

	ASSERT_EQ(first_recorded_after_assignment, size_t{ 0 });
	ASSERT_EQ(second_recorded_after_assignment, size_t{ 1 });
	ASSERT_TRUE(second.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, moved_concurrent_holder_locked_again_keeps_resource_type)
{
	debug_owner owner;
	tracked_concurrent_holder lock(owner, std::source_location::current(), typeid(int));
	auto moved_lock = std::move(lock);
	moved_lock.unlock();

	moved_lock.lock();

	const auto recorded = owner.get_concurrent_lock_details();
	ASSERT_EQ(recorded.size(), size_t{ 1 });
	ASSERT_EQ(recorded.begin()->second.ResourceType, std::optional(std::type_index(typeid(int))));
}

TEST_F(test_lock_owner, move_assigned_concurrent_holder_locked_again_has_resource_type_of_its_source)
{
	debug_owner first;
	debug_owner second;
	tracked_concurrent_holder lock(first, std::source_location::current());
	lock = tracked_concurrent_holder(second, std::source_location::current(), typeid(int));
	lock.unlock();

	lock.lock();

	const auto recorded = second.get_concurrent_lock_details();
	ASSERT_EQ(recorded.size(), size_t{ 1 });
	ASSERT_EQ(recorded.begin()->second.ResourceType, std::optional(std::type_index(typeid(int))));
}

TEST_F(test_lock_owner, concurrent_details_describe_acquisition)
{
	debug_owner owner;
	const auto before = std::chrono::system_clock::now();

	const auto locked_at_line = std::source_location::current().line() + 1;
	auto lock = owner.concurrent();

	const auto after = std::chrono::system_clock::now();
	const auto recorded = owner.get_concurrent_lock_details();
	ASSERT_EQ(recorded.size(), size_t{ 1 });
	const auto& details = recorded.begin()->second;
	ASSERT_STREQ(details.Location.file_name(), std::source_location::current().file_name());
	ASSERT_EQ(details.Location.line(), locked_at_line);
	ASSERT_EQ(details.ThreadId, std::this_thread::get_id());
	ASSERT_EQ(details.MutexType, std::type_index(typeid(std::shared_mutex)));
	ASSERT_TRUE(lies_between(details.AcquiredAt, before, after));
	ASSERT_FALSE(details.ResourceType.has_value());
}

TEST_F(test_lock_owner, owner_of_plain_mutex_records_exclusive_holder)
{
	synchronization::lock_owner_debug<std::mutex> owner;

	auto lock = owner.exclusive();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->MutexType, std::type_index(typeid(std::mutex)));
}

TEST_F(test_lock_owner, owner_of_plain_mutex_offers_no_concurrent_lock)
{
	using plain_owner = synchronization::lock_owner_debug<std::mutex>;

	static_assert(hands_out_concurrent_holder<debug_owner>);
	static_assert(records_concurrent_holders<debug_owner>);
	static_assert(!hands_out_concurrent_holder<plain_owner>);
	static_assert(!records_concurrent_holders<plain_owner>);
}

TEST_F(test_lock_owner, release_owner_keeps_no_lock_details)
{
	static_assert(records_exclusive_holder<debug_owner>);
	static_assert(records_exclusive_holder<runtime_owner>);
	static_assert(!records_exclusive_holder<release_owner>);
	static_assert(!records_concurrent_holders<release_owner>);
}

TEST_F(test_lock_owner, exclusive_wait_lets_another_thread_lock_until_predicate_holds)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool ready = false;
	auto lock = owner.exclusive();
	auto notifier = std::async(std::launch::async, [&]()
		{
			{
				auto other_lock = owner.exclusive();
				ready = true;
			}
			condition.notify_all();
		});

	lock.wait(condition, [&ready]()
		{
			return ready;
		});

	ASSERT_TRUE(ready);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, concurrent_wait_lets_writer_lock_until_predicate_holds)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool ready = false;
	auto lock = owner.concurrent();
	auto writer = std::async(std::launch::async, [&]()
		{
			{
				auto other_lock = owner.exclusive();
				ready = true;
			}
			condition.notify_all();
		});

	lock.wait(condition, [&ready]()
		{
			return ready;
		});

	ASSERT_TRUE(ready);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, wait_without_predicate_releases_lock_until_notified)
{
	debug_owner owner;
	std::condition_variable_any condition;
	std::atomic<bool> notified = false;
	std::promise<void> locked;
	auto locked_future = locked.get_future();
	auto waiter = std::async(std::launch::async, [&]()
		{
			auto lock = owner.exclusive();
			locked.set_value();
			while (!notified)
				lock.wait(condition);
		});
	locked_future.wait();

	auto notifier = std::async(std::launch::async, [&]()
		{
			{
				auto lock = owner.exclusive();
				notified = true;
			}
			condition.notify_all();
		});
	const bool locked_during_wait = finishes_in_time(notifier);
	notified = true;

	ASSERT_TRUE(locked_during_wait);
}

TEST_F(test_lock_owner, waiting_exclusive_holder_is_not_recorded)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool finish = false;
	bool recorded_during_wait = true;
	std::promise<void> locked;
	auto locked_future = locked.get_future();
	auto waiter = std::async(std::launch::async, [&]()
		{
			auto lock = owner.exclusive();
			locked.set_value();
			lock.wait(condition, [&finish]()
				{
					return finish;
				});
		});
	locked_future.wait();

	{
		auto reader = owner.concurrent();
		recorded_during_wait = owner.get_exclusive_lock_details().has_value();
	}
	{
		auto writer = owner.exclusive();
		finish = true;
	}
	condition.notify_all();

	ASSERT_FALSE(recorded_during_wait);
}

TEST_F(test_lock_owner, exclusive_wait_restores_details_of_waiting_holder)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool ready = false;
	const auto locked_at_line = std::source_location::current().line() + 1;
	auto lock = owner.exclusive();
	auto notifier = std::async(std::launch::async, [&]()
		{
			{
				auto other_lock = owner.exclusive();
				ready = true;
			}
			condition.notify_all();
		});

	lock.wait(condition, [&ready]()
		{
			return ready;
		});
	notifier.get();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ThreadId, std::this_thread::get_id());
	ASSERT_EQ(details->Location.line(), locked_at_line);
}

TEST_F(test_lock_owner, waiting_concurrent_holder_is_not_recorded)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool finish = false;
	std::size_t recorded_during_wait = 1;
	std::promise<void> locked;
	auto locked_future = locked.get_future();
	auto waiter = std::async(std::launch::async, [&]()
		{
			auto lock = owner.concurrent();
			locked.set_value();
			lock.wait(condition, [&finish]()
				{
					return finish;
				});
		});
	locked_future.wait();

	{
		auto writer = owner.exclusive();
		recorded_during_wait = owner.get_concurrent_lock_details().size();
		finish = true;
	}
	condition.notify_all();

	ASSERT_EQ(recorded_during_wait, std::size_t{ 0 });
}

TEST_F(test_lock_owner, concurrent_wait_restores_details_of_waiting_holder)
{
	debug_owner owner;
	std::condition_variable_any condition;
	bool ready = false;
	const auto locked_at_line = std::source_location::current().line() + 1;
	auto lock = owner.concurrent();
	auto notifier = std::async(std::launch::async, [&]()
		{
			{
				auto other_lock = owner.exclusive();
				ready = true;
			}
			condition.notify_all();
		});

	lock.wait(condition, [&ready]()
		{
			return ready;
		});
	notifier.get();

	const auto details = owner.get_concurrent_lock_details();
	ASSERT_EQ(details.size(), std::size_t{ 1 });
	ASSERT_EQ(details.begin()->second.ThreadId, std::this_thread::get_id());
	ASSERT_EQ(details.begin()->second.Location.line(), locked_at_line);
}

TEST_F(test_lock_owner, holder_of_shared_mutex_waits_only_on_condition_variable_any)
{
	using plain_exclusive_holder = synchronization::exclusive_lock_holder<std::mutex, synchronization::lock_tracking_enabled>;

	static_assert(waits_on<tracked_exclusive_holder, std::condition_variable_any>);
	static_assert(waits_on<tracked_concurrent_holder, std::condition_variable_any>);
	static_assert(waits_on<plain_exclusive_holder, std::condition_variable>);
	static_assert(!waits_on<tracked_exclusive_holder, std::condition_variable>);
	static_assert(!waits_with_predicate_on<tracked_exclusive_holder, std::condition_variable>);
	static_assert(!waits_for_time_on<tracked_exclusive_holder, std::condition_variable>);
	static_assert(!waits_for_time_with_predicate_on<tracked_exclusive_holder, std::condition_variable>);
	static_assert(!waits_on<tracked_concurrent_holder, std::condition_variable>);
}

TEST_F(test_lock_owner, timed_wait_without_notification_times_out)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();

	const auto status = lock.wait_for(condition, 0ms);

	ASSERT_EQ(status, std::cv_status::timeout);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_lock_owner, timed_wait_reports_predicate_that_does_not_hold_in_time)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();

	const bool predicate_held = lock.wait_for(condition, 0ms, []()
		{
			return false;
		});

	ASSERT_FALSE(predicate_held);
}

TEST_F(test_lock_owner, concurrent_timed_wait_without_notification_times_out)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.concurrent();

	const auto status = lock.wait_for(condition, 0ms);

	ASSERT_EQ(status, std::cv_status::timeout);
	ASSERT_TRUE(lock.owns_lock());
}

#if defined(JANECEKVIT_HAS_JTHREAD)
TEST_F(test_lock_owner, requested_stop_ends_wait)
{
	debug_owner owner;
	std::condition_variable_any condition;
	std::stop_source stop;
	stop.request_stop();
	auto lock = owner.exclusive();

	const bool predicate_held = lock.wait(condition, stop.get_token(), []()
		{
			return false;
		});

	ASSERT_FALSE(predicate_held);
}

TEST_F(test_lock_owner, requested_stop_ends_timed_wait)
{
	debug_owner owner;
	std::condition_variable_any condition;
	std::stop_source stop;
	stop.request_stop();
	auto lock = owner.exclusive();

	const bool predicate_held = lock.wait_for(condition, stop.get_token(), 60s, []()
		{
			return false;
		});

	ASSERT_FALSE(predicate_held);
}

TEST_F(test_lock_owner, stoppable_wait_reports_predicate_that_holds)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();

	const bool predicate_held = lock.wait(condition, std::stop_token{}, []()
		{
			return true;
		});

	ASSERT_TRUE(predicate_held);
}

TEST_F(test_lock_owner, stoppable_timed_wait_reports_predicate_that_holds)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();

	const bool predicate_held = lock.wait_for(condition, std::stop_token{}, 0ms, []()
		{
			return true;
		});

	ASSERT_TRUE(predicate_held);
}

TEST_F(test_lock_owner, stoppable_wait_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			std::ignore = lock.wait(condition, std::stop_token{}, []()
				{
					return true;
				});
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}

TEST_F(test_lock_owner, stoppable_timed_wait_of_unlocked_holder_reports_operation_not_permitted)
{
	debug_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();
	lock.unlock();

	const auto reported = error_reported_by([&lock, &condition]()
		{
			std::ignore = lock.wait_for(condition, std::stop_token{}, 0ms, []()
				{
					return true;
				});
		});

	ASSERT_EQ(reported, std::errc::operation_not_permitted);
}
#endif

TEST_F(test_lock_owner, wait_leaves_lvalue_predicate_intact)
{
	debug_owner owner;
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

TEST_F(test_lock_owner, wait_of_untracked_holder_records_nothing)
{
	runtime_owner owner;
	std::condition_variable_any condition;
	auto lock = owner.exclusive();

	lock.wait(condition, []()
		{
			return true;
		});

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, runtime_owner_records_nothing_until_tracking_is_enabled)
{
	runtime_owner owner;

	auto lock = owner.concurrent();

	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, exclusive_holder_built_with_location_is_recorded_while_runtime_tracking_is_disabled)
{
	runtime_owner owner;

	synchronization::exclusive_lock_holder<std::shared_mutex, synchronization::lock_tracking_runtime> lock(owner, std::source_location::current());

	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, concurrent_holder_built_with_location_is_recorded_while_runtime_tracking_is_disabled)
{
	runtime_owner owner;

	synchronization::concurrent_lock_holder<std::shared_mutex, synchronization::lock_tracking_runtime> lock(owner, std::source_location::current());

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 1 });
}

TEST_F(test_lock_owner, runtime_owner_records_exclusive_holder_once_tracking_is_enabled)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();

	auto lock = owner.exclusive();

	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, runtime_owner_records_concurrent_holder_once_tracking_is_enabled)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();

	auto lock = owner.concurrent();

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 1 });
}

TEST_F(test_lock_owner, runtime_owner_records_nothing_after_tracking_is_disabled)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	synchronization::lock_tracking_runtime::disable_tracking();

	auto lock = owner.exclusive();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, holder_recorded_before_tracking_was_disabled_drops_its_details)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	auto lock = owner.exclusive();
	synchronization::lock_tracking_runtime::disable_tracking();

	lock.unlock();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, lock_records_holder_made_before_tracking_was_enabled)
{
	runtime_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	synchronization::lock_tracking_runtime::enable_tracking();

	lock.lock();

	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, lock_does_not_record_holder_after_tracking_was_disabled)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	auto lock = owner.exclusive();
	lock.unlock();
	synchronization::lock_tracking_runtime::disable_tracking();

	lock.lock();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, try_lock_does_not_record_holder_after_tracking_was_disabled)
{
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	auto lock = owner.exclusive();
	lock.unlock();
	synchronization::lock_tracking_runtime::disable_tracking();

	std::ignore = lock.try_lock();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, callback_gets_mutex_of_locked_owner)
{
	std::vector<const void*> logged_mutexes;
	debug_owner first_owner;
	debug_owner second_owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&logged_mutexes](const synchronization::lock_information&, const void* mutex)
		{
			logged_mutexes.emplace_back(mutex);
		});

	{
		auto first_lock = first_owner.exclusive();
		auto second_lock = second_owner.exclusive();
	}

	ASSERT_EQ(logged_mutexes, (std::vector<const void*>{ first_owner.get_mutex().get(), second_owner.get_mutex().get() }));
}

TEST_F(test_lock_owner, callback_gets_details_of_acquisition)
{
	std::optional<synchronization::lock_information> logged;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&logged](const synchronization::lock_information& information, const void*)
		{
			if (!logged.has_value())
				logged = information;
		});

	const auto locked_at_line = std::source_location::current().line() + 1;
	auto lock = owner.exclusive();

	ASSERT_TRUE(logged.has_value());
	ASSERT_STREQ(logged->Location.file_name(), std::source_location::current().file_name());
	ASSERT_EQ(logged->Location.line(), locked_at_line);
	ASSERT_EQ(logged->ThreadId, std::this_thread::get_id());
	ASSERT_EQ(logged->MutexType, std::type_index(typeid(std::shared_mutex)));
	ASSERT_FALSE(logged->ResourceType.has_value());
}

TEST_F(test_lock_owner, callback_is_called_for_each_concurrent_holder)
{
	int events = 0;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	auto lock = owner.concurrent();
	const held_by_another_thread other_reader(owner, access::concurrent);

	ASSERT_EQ(events, 2);
}

TEST_F(test_lock_owner, lock_of_unlocked_holder_is_reported_to_callback)
{
	int events = 0;
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	lock.lock();

	ASSERT_EQ(events, 1);
}

TEST_F(test_lock_owner, successful_try_lock_is_reported_to_callback)
{
	int events = 0;
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	std::ignore = lock.try_lock();

	ASSERT_EQ(events, 1);
}

TEST_F(test_lock_owner, failed_try_lock_is_not_reported_to_callback)
{
	int events = 0;
	debug_owner owner;
	auto lock = owner.exclusive();
	lock.unlock();
	const held_by_another_thread other_holder(owner, access::exclusive);
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	std::ignore = lock.try_lock();

	ASSERT_EQ(events, 0);
}

TEST_F(test_lock_owner, callback_is_not_called_while_runtime_tracking_is_disabled)
{
	int events = 0;
	runtime_owner owner;
	synchronization::lock_tracking_runtime::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(events, 0);
}

TEST_F(test_lock_owner, callback_set_through_one_policy_is_called_for_owner_of_another)
{
	int events = 0;
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	auto lock = owner.exclusive();

	ASSERT_EQ(events, 1);
}

TEST_F(test_lock_owner, cleared_callback_is_not_called)
{
	int events = 0;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
		});

	synchronization::lock_tracking_enabled::clear_logging_callback();
	auto lock = owner.exclusive();

	ASSERT_EQ(events, 0);
}

TEST_F(test_lock_owner, exception_from_callback_does_not_break_lock)
{
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[](const synchronization::lock_information&, const void*)
		{
			throw std::runtime_error("callback failure");
		});

	auto lock = owner.exclusive();

	ASSERT_TRUE(lock.owns_lock());
	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, lock_taken_inside_callback_is_not_reported)
{
	int events = 0;
	debug_owner locked_by_callback;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events, &locked_by_callback](const synchronization::lock_information&, const void*)
		{
			++events;
			if (events > 1)
				return;

			auto nested_lock = locked_by_callback.exclusive();
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(events, 1);
}

TEST_F(test_lock_owner, locking_keeps_no_extra_reference_to_mutex)
{
	std::vector<long> use_counts_during_lock;
	runtime_owner owner;
	synchronization::lock_tracking_runtime::enable_tracking();
	synchronization::lock_tracking_runtime::set_logging_callback(
		[&use_counts_during_lock, &owner](const synchronization::lock_information&, const void*)
		{
			use_counts_during_lock.emplace_back(owner.get_mutex().use_count());
		});

	{
		auto lock = owner.exclusive();
	}

	ASSERT_EQ(use_counts_during_lock, std::vector<long>{ 1 });
}

TEST_F(test_lock_owner, lock_is_not_blocked_while_callback_is_being_cleared)
{
	std::promise<void> callback_entered;
	std::promise<void> callback_release;
	std::atomic<bool> first_call = true;
	debug_owner reporting_owner;
	debug_owner other_owner;

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&callback_entered, &first_call, released = callback_release.get_future().share()](const synchronization::lock_information&, const void*)
		{
			if (!first_call.exchange(false))
				return;

			callback_entered.set_value();
			released.wait();
		});

	auto entered_future = callback_entered.get_future();
	auto reporting = std::async(std::launch::async, [&reporting_owner]()
		{
			auto lock = reporting_owner.exclusive();
		});
	const auto entered = entered_future.wait_for(wait_timeout);

	auto clearing = std::async(std::launch::async, []()
		{
			synchronization::lock_tracking_enabled::clear_logging_callback();
		});
	const auto cleared = clearing.wait_for(50ms);

	auto locking = std::async(std::launch::async, [&other_owner]()
		{
			auto lock = other_owner.exclusive();
		});
	const auto locked = locking.wait_for(wait_timeout);
	callback_release.set_value();

	ASSERT_EQ(entered, std::future_status::ready);
	ASSERT_EQ(cleared, std::future_status::timeout);
	ASSERT_EQ(locked, std::future_status::ready);
}

TEST_F(test_lock_owner, details_may_be_read_while_other_threads_lock)
{
	debug_owner owner;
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

TEST_F(test_lock_owner, copy_of_owner_shares_mutex)
{
	debug_owner owner;

	const auto copy = owner;

	ASSERT_EQ(copy.get_mutex(), owner.get_mutex());
}

TEST_F(test_lock_owner, move_of_owner_leaves_source_sharing_mutex)
{
	debug_owner source;

	const debug_owner target(std::move(source));

	ASSERT_NE(source.get_mutex(), nullptr);
	ASSERT_EQ(source.get_mutex(), target.get_mutex());
}

TEST_F(test_lock_owner, move_assignment_of_owner_leaves_source_sharing_mutex)
{
	debug_owner source;
	debug_owner target;

	target = std::move(source);

	ASSERT_NE(source.get_mutex(), nullptr);
	ASSERT_EQ(source.get_mutex(), target.get_mutex());
}

TEST_F(test_lock_owner, copy_of_owner_records_holder_of_original)
{
	debug_owner owner;
	const auto copy = owner;

	auto lock = owner.exclusive();

	ASSERT_TRUE(copy.get_exclusive_lock_details().has_value());
}

TEST_F(test_lock_owner, copy_of_owner_forgets_holder_that_original_no_longer_records)
{
	debug_owner owner;
	auto lock = owner.concurrent();
	const auto copy = owner;

	lock.unlock();

	ASSERT_TRUE(copy.get_concurrent_lock_details().empty());
}

TEST_F(test_lock_owner, owner_may_be_copied_while_other_threads_lock)
{
	debug_owner owner;
	std::atomic<bool> stop = false;
	auto reader = std::async(std::launch::async, [&]()
		{
			while (!stop)
				auto lock = owner.concurrent();
		});

	for (int i = 0; i < 20000; i++)
	{
		const auto copy = owner;
	}

	stop = true;
	reader.get();
}

TEST_F(test_lock_owner, last_tracked_owner_waits_for_running_holder)
{
	auto owner = std::make_unique<debug_owner>();
	auto lock = owner->exclusive();
	auto destroyed = std::async(std::launch::async, [last_owner = std::move(owner)]() mutable
		{
			last_owner.reset();
		});

	const auto status_while_locked = destroyed.wait_for(50ms);
	lock.unlock();

	ASSERT_EQ(status_while_locked, std::future_status::timeout);
	ASSERT_TRUE(finishes_in_time(destroyed));
}

TEST_F(test_lock_owner, destroyed_owner_reports_no_lock_to_callback)
{
	int logged = 0;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&logged](const synchronization::lock_information&, const void*)
		{
			++logged;
		});

	{
		const debug_owner owner;
	}

	ASSERT_EQ(logged, 0);
}

TEST_F(test_lock_owner, destroyed_copy_of_owner_does_not_wait_for_holder_of_original)
{
	debug_owner owner;
	auto lock = owner.exclusive();
	auto copy_destroyed = std::async(std::launch::async, [&owner]()
		{
			const auto copy = owner;
		});

	const bool destroyed_while_locked = finishes_in_time(copy_destroyed);
	lock.unlock();

	ASSERT_TRUE(destroyed_while_locked);
}

TEST_F(test_lock_owner, lock_owner_alias_follows_build_configuration)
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
}

TEST_F(test_lock_owner, lock_holder_converts_to_bool_only_explicitly)
{
	using exclusive_holder_type = decltype(std::declval<debug_owner&>().exclusive());
	using concurrent_holder_type = decltype(std::declval<debug_owner&>().concurrent());

	static_assert(std::is_constructible_v<bool, exclusive_holder_type>);
	static_assert(std::is_constructible_v<bool, concurrent_holder_type>);
	static_assert(!std::is_convertible_v<exclusive_holder_type, bool>);
	static_assert(!std::is_convertible_v<concurrent_holder_type, bool>);
}

TEST_F(test_lock_owner, locking_may_throw)
{
	static_assert(!noexcept(std::declval<release_owner&>().exclusive()));
	static_assert(!noexcept(std::declval<const release_owner&>().concurrent()));
	static_assert(!noexcept(std::declval<debug_owner&>().exclusive()));
	static_assert(!noexcept(std::declval<const debug_owner&>().get_concurrent_lock_details()));
}

TEST_F(test_lock_owner, callback_may_clear_itself)
{
	int events = 0;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			++events;
			synchronization::lock_tracking_enabled::clear_logging_callback();
		});

	owner.exclusive().unlock();
	owner.exclusive().unlock();

	ASSERT_EQ(events, 1);
}

TEST_F(test_lock_owner, callback_may_replace_itself)
{
	std::vector<int> events;
	debug_owner owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&events](const synchronization::lock_information&, const void*)
		{
			synchronization::lock_tracking_enabled::set_logging_callback(
				[&events](const synchronization::lock_information&, const void*)
				{
					events.emplace_back(2);
				});
			events.emplace_back(1);
		});

	owner.exclusive().unlock();
	owner.exclusive().unlock();

	ASSERT_EQ(events, (std::vector<int>{ 1, 2 }));
}

TEST_F(test_lock_owner, destroyed_callback_is_not_called_by_static_destructor)
{
	GTEST_FLAG_SET(death_test_style, "threadsafe");

	ASSERT_EXIT(lock_in_static_destructor(), ::testing::ExitedWithCode(0), "");
}

#if defined(JANECEKVIT_HAS_JTHREAD)
TEST_F(test_lock_owner, wait_with_stop_token_needs_condition_variable_any)
{
	using holder = decltype(std::declval<synchronization::lock_owner<std::mutex>&>().exclusive());

	static_assert(waits_with_stop_token<holder, std::condition_variable_any>);
	static_assert(!waits_with_stop_token<holder, std::condition_variable>);
}
#endif

TEST_F(test_lock_owner, new_callback_is_used_while_replaced_one_still_runs)
{
	std::promise<void> replaced_entered;
	std::promise<void> replaced_release;
	std::promise<void> new_entered;
	std::atomic<bool> replaced_called = false;
	std::atomic<bool> new_called = false;
	std::atomic<bool> stop = false;
	debug_owner reporting_owner;
	debug_owner other_owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&, released = replaced_release.get_future().share()](const synchronization::lock_information&, const void*)
		{
			if (replaced_called.exchange(true))
				return;

			replaced_entered.set_value();
			released.wait();
		});
	auto reporting = std::async(std::launch::async, [&reporting_owner]()
		{
			reporting_owner.exclusive().unlock();
		});
	replaced_entered.get_future().wait();

	auto replacing = std::async(std::launch::async, [&]()
		{
			synchronization::lock_tracking_enabled::set_logging_callback(
				[&](const synchronization::lock_information&, const void*)
				{
					if (!new_called.exchange(true))
						new_entered.set_value();
				});
		});
	auto locking = std::async(std::launch::async, [&]()
		{
			while (!stop)
				other_owner.exclusive().unlock();
		});
	const auto new_used = new_entered.get_future().wait_for(wait_timeout);
	const auto replaced = replacing.wait_for(0ms);
	stop = true;
	replaced_release.set_value();
	locking.wait();
	replacing.wait();

	ASSERT_EQ(new_used, std::future_status::ready);
	ASSERT_EQ(replaced, std::future_status::timeout);
}

TEST_F(test_lock_owner, callback_clearing_itself_waits_for_no_other_callback)
{
	std::promise<void> first_entered;
	std::promise<void> release;
	std::atomic<bool> first_called = false;
	debug_owner first_owner;
	debug_owner second_owner;
	synchronization::lock_tracking_enabled::set_logging_callback(
		[&, released = release.get_future().share()](const synchronization::lock_information&, const void*)
		{
			if (first_called.exchange(true))
			{
				synchronization::lock_tracking_enabled::clear_logging_callback();
				return;
			}

			first_entered.set_value();
			released.wait();
		});
	auto first = std::async(std::launch::async, [&first_owner]()
		{
			first_owner.exclusive().unlock();
		});
	first_entered.get_future().wait();
	auto second = std::async(std::launch::async, [&second_owner]()
		{
			second_owner.exclusive().unlock();
		});
	const auto second_finished = second.wait_for(wait_timeout);

	auto clearing = std::async(std::launch::async, []()
		{
			synchronization::lock_tracking_enabled::clear_logging_callback();
		});
	const auto cleared_during_first = clearing.wait_for(50ms);
	release.set_value();
	const auto cleared_after_first = clearing.wait_for(wait_timeout);

	ASSERT_EQ(second_finished, std::future_status::ready);
	ASSERT_EQ(cleared_during_first, std::future_status::timeout);
	ASSERT_EQ(cleared_after_first, std::future_status::ready);
}

} // namespace
} // namespace framework_tests
