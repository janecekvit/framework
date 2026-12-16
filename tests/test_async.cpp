#include "janecekvit/thread/async.h"

#include <chrono>
#include <condition_variable>
#include <coroutine>
#include <future>
#include <gtest/gtest.h>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using namespace janecekvit::thread;

namespace framework_tests
{
namespace
{
constexpr std::chrono::seconds no_wait{ 0 };

class manual_event
{
public:
	bool await_ready() const noexcept
	{
		return false;
	}

	void await_suspend(std::coroutine_handle<> awaiting) noexcept
	{
		_awaiting = awaiting;
	}

	void await_resume() const noexcept
	{
	}

	[[nodiscard]] bool is_awaited() const noexcept
	{
		return static_cast<bool>(_awaiting);
	}

	void resume()
	{
		std::exchange(_awaiting, nullptr).resume();
	}

private:
	std::coroutine_handle<> _awaiting;
};

async::task<int> return_value(int value)
{
	co_return value;
}

async::task<int> value_or_throw(int value, bool fail)
{
	if (fail)
		throw std::runtime_error("failed");

	co_return value;
}

async::task<> set_flag(bool& flag)
{
	flag = true;
	co_return;
}

async::task<> hold(std::shared_ptr<int>)
{
	co_return;
}

async::task<std::unique_ptr<int>> make_boxed(int value)
{
	co_return std::make_unique<int>(value);
}

async::task<int> add_one(async::task<int> inner)
{
	co_return co_await std::move(inner) + 1;
}

async::task<std::string> message_of_failure(async::task<int> inner)
{
	try
	{
		static_cast<void>(co_await std::move(inner));
	}
	catch (const std::runtime_error& error)
	{
		co_return error.what();
	}

	co_return "no exception";
}

async::task<int> value_after(manual_event& event, int value)
{
	co_await event;
	co_return value;
}

async::task<> set_flag_after(manual_event& event, bool& flag)
{
	co_await event;
	flag = true;
}

async::task<> count_steps(manual_event& event, int& steps)
{
	steps = 1;
	co_await event;
	steps = 2;
}

async::task<std::thread::id> thread_after(manual_event& event)
{
	co_await event;
	co_return std::this_thread::get_id();
}

async::task<int> spawned_value_plus_one(async::task<int> inner)
{
	auto running = async::spawn(std::move(inner));
	co_return co_await std::move(running) + 1;
}

async::task<int> boxed_value_of_spawned(int value)
{
	auto boxed = co_await async::spawn(make_boxed(value));
	co_return *boxed;
}

async::task<> await_spawned(async::task<> inner)
{
	co_await async::spawn(std::move(inner));
}

async::task<std::thread::id> thread_after_spawned(manual_event& event)
{
	static_cast<void>(co_await async::spawn(value_after(event, 1)));
	co_return std::this_thread::get_id();
}

#if defined(JANECEKVIT_HAS_JTHREAD)

constexpr std::chrono::seconds wait_timeout{ 10 };

template <typename _T>
[[nodiscard]] ::testing::AssertionResult finishes(const std::future<_T>& future)
{
	if (future.wait_for(wait_timeout) == std::future_status::ready)
		return ::testing::AssertionSuccess();

	return ::testing::AssertionFailure() << "the task did not finish in time";
}

class rendezvous
{
public:
	explicit rendezvous(int expected)
		: _expected(expected)
	{
	}

	[[nodiscard]] bool arrive_and_wait()
	{
		std::unique_lock lock(_mutex);
		++_arrived;
		_condition.notify_all();
		return _condition.wait_for(lock, wait_timeout, [this]()
			{
				return _arrived >= _expected;
			});
	}

private:
	std::mutex _mutex;
	std::condition_variable _condition;
	int _arrived = 0;
	int _expected;
};

async::task<std::thread::id> thread_after_schedule(sync_thread_pool& pool)
{
	co_await pool.schedule();
	co_return std::this_thread::get_id();
}

async::task<bool> meet_on_pool(sync_thread_pool& pool, rendezvous& meeting)
{
	co_await pool.schedule();
	co_return meeting.arrive_and_wait();
}

async::task<bool> meet_twice_on_pool_through_spawn(sync_thread_pool& pool, rendezvous& meeting)
{
	auto first = async::spawn(meet_on_pool(pool, meeting));
	auto second = async::spawn(meet_on_pool(pool, meeting));
	const bool first_met = co_await std::move(first);
	const bool second_met = co_await std::move(second);
	const bool both_met = first_met && second_met;
	co_return both_met;
}

async::task<std::thread::id> thread_of_cancellation_after_schedule(sync_thread_pool& pool)
{
	try
	{
		co_await pool.schedule();
	}
	catch (const async::operation_canceled&)
	{
		co_return std::this_thread::get_id();
	}

	co_return std::thread::id{};
}

async::task<std::thread::id> thread_after_schedule_repeated_on_cancellation(sync_thread_pool& pool)
{
	auto scheduled = pool.schedule();
	try
	{
		co_await scheduled;
	}
	catch (const async::operation_canceled&)
	{
	}

	co_await scheduled;
	co_return std::this_thread::get_id();
}

async::task<int> value_unless_stopped(manual_event& event, std::stop_token token)
{
	co_await event;
	async::throw_if_stop_requested(token);
	co_return 1;
}

#endif

class test_async : public ::testing::Test
{
};

TEST_F(test_async, task_does_not_run_before_it_is_awaited)
{
	bool flag = false;
	auto pending = set_flag(flag);
	ASSERT_FALSE(flag);

	async::sync_wait(std::move(pending));
	ASSERT_TRUE(flag);
}

TEST_F(test_async, sync_wait_returns_result)
{
	ASSERT_EQ(async::sync_wait(return_value(5)), 5);
}

TEST_F(test_async, sync_wait_rethrows_exception)
{
	ASSERT_THROW(static_cast<void>(async::sync_wait(value_or_throw(1, true))), std::runtime_error);
}

TEST_F(test_async, sync_wait_returns_move_only_result)
{
	ASSERT_EQ(*async::sync_wait(make_boxed(5)), 5);
}

TEST_F(test_async, await_returns_result_of_inner_task)
{
	ASSERT_EQ(async::sync_wait(add_one(add_one(return_value(1)))), 3);
}

TEST_F(test_async, await_rethrows_exception_of_inner_task)
{
	ASSERT_EQ(async::sync_wait(message_of_failure(value_or_throw(1, true))), "failed");
}

TEST_F(test_async, task_that_never_ran_releases_its_arguments)
{
	auto resource = std::make_shared<int>(1);
	{
		auto pending = hold(resource);
		ASSERT_EQ(resource.use_count(), 2);
	}

	ASSERT_EQ(resource.use_count(), 1);
}

TEST_F(test_async, move_assignment_destroys_replaced_task)
{
	auto replaced = std::make_shared<int>(1);
	auto kept = std::make_shared<int>(2);
	auto pending = hold(replaced);
	pending = hold(kept);

	ASSERT_EQ(replaced.use_count(), 1);
	ASSERT_EQ(kept.use_count(), 2);
}

TEST_F(test_async, finished_task_releases_its_arguments)
{
	auto resource = std::make_shared<int>(1);
	async::sync_wait(hold(resource));

	ASSERT_EQ(resource.use_count(), 1);
}

TEST_F(test_async, start_runs_task_up_to_its_first_suspension)
{
	manual_event event;
	int steps = 0;
	auto finished = async::start(count_steps(event, steps));
	ASSERT_EQ(steps, 1);
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_EQ(steps, 2);
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::ready);
}

TEST_F(test_async, start_stores_exception_in_future)
{
	auto result = async::start(value_or_throw(1, true));
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, task_finishes_after_its_future_is_discarded)
{
	manual_event event;
	bool finished = false;
	std::ignore = async::start(set_flag_after(event, finished));
	ASSERT_TRUE(event.is_awaited());

	event.resume();
	ASSERT_TRUE(finished);
}

TEST_F(test_async, spawn_runs_task_up_to_its_first_suspension)
{
	manual_event event;
	int steps = 0;
	auto running = async::spawn(count_steps(event, steps));
	ASSERT_EQ(steps, 1);

	event.resume();
	ASSERT_EQ(steps, 2);
}

TEST_F(test_async, await_on_spawned_task_that_has_finished_gives_its_result)
{
	auto result = async::start(spawned_value_plus_one(return_value(4)));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, await_on_running_spawned_task_continues_when_it_finishes)
{
	manual_event event;
	auto result = async::start(spawned_value_plus_one(value_after(event, 4)));
	ASSERT_TRUE(event.is_awaited());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, await_on_spawned_task_rethrows_its_exception)
{
	auto result = async::start(spawned_value_plus_one(value_or_throw(1, true)));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, await_on_spawned_task_returns_move_only_result)
{
	auto result = async::start(boxed_value_of_spawned(7));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 7);
}

TEST_F(test_async, await_on_spawned_task_without_result_waits_until_it_finishes)
{
	manual_event event;
	bool flag = false;
	auto finished = async::start(await_spawned(set_flag_after(event, flag)));
	ASSERT_TRUE(event.is_awaited());
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_TRUE(flag);
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::ready);
}

TEST_F(test_async, discarded_spawned_task_finishes_on_its_own)
{
	manual_event event;
	bool finished = false;
	std::ignore = async::spawn(set_flag_after(event, finished));
	ASSERT_TRUE(event.is_awaited());

	event.resume();
	ASSERT_TRUE(finished);
}

TEST_F(test_async, coroutine_awaiting_spawned_task_continues_on_thread_that_finished_it)
{
	manual_event event;
	auto resumed_on = async::start(thread_after_spawned(event));
	ASSERT_TRUE(event.is_awaited());

	std::thread::id completing_thread;
	std::thread completer([&event, &completing_thread]()
		{
			completing_thread = std::this_thread::get_id();
			event.resume();
		});
	completer.join();

	ASSERT_EQ(resumed_on.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(resumed_on.get(), completing_thread);
}

TEST_F(test_async, awaiting_coroutine_continues_on_thread_that_completed_operation)
{
	manual_event event;
	auto resumed_on = async::start(thread_after(event));
	ASSERT_TRUE(event.is_awaited());

	std::thread::id completing_thread;
	std::thread completer([&event, &completing_thread]()
		{
			completing_thread = std::this_thread::get_id();
			event.resume();
		});
	completer.join();

	ASSERT_EQ(resumed_on.get(), completing_thread);
}

TEST_F(test_async, when_all_starts_every_task_before_any_finishes)
{
	manual_event first_event;
	manual_event second_event;
	auto results = async::start(async::when_all(value_after(first_event, 1), value_after(second_event, 2)));
	ASSERT_TRUE(first_event.is_awaited());
	ASSERT_TRUE(second_event.is_awaited());

	first_event.resume();
	second_event.resume();
}

TEST_F(test_async, when_all_returns_results_in_argument_order)
{
	manual_event first_event;
	manual_event second_event;
	auto results = async::start(async::when_all(value_after(first_event, 1), value_after(second_event, 2)));
	ASSERT_TRUE(first_event.is_awaited());
	ASSERT_TRUE(second_event.is_awaited());

	second_event.resume();
	first_event.resume();
	ASSERT_EQ(results.get(), std::make_tuple(1, 2));
}

TEST_F(test_async, when_all_finishes_only_after_last_task)
{
	manual_event first_event;
	manual_event second_event;
	auto results = async::start(async::when_all(value_after(first_event, 1), value_after(second_event, 2)));
	ASSERT_TRUE(first_event.is_awaited());
	ASSERT_TRUE(second_event.is_awaited());

	first_event.resume();
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::timeout);

	second_event.resume();
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::ready);
}

TEST_F(test_async, when_all_rethrows_exception_after_all_tasks_finished)
{
	manual_event event;
	bool second_finished = false;
	auto results = async::start(async::when_all(value_or_throw(1, true), set_flag_after(event, second_finished)));
	ASSERT_TRUE(event.is_awaited());
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_TRUE(second_finished);
	ASSERT_THROW(static_cast<void>(results.get()), std::runtime_error);
}

TEST_F(test_async, when_all_returns_monostate_for_void_task)
{
	bool flag = false;
	const std::tuple<int, std::monostate> results = async::sync_wait(async::when_all(return_value(5), set_flag(flag)));

	ASSERT_EQ(std::get<0>(results), 5);
	ASSERT_TRUE(flag);
}

TEST_F(test_async, when_all_of_vector_returns_results_in_vector_order)
{
	manual_event first_event;
	manual_event second_event;
	std::vector<async::task<int>> tasks;
	tasks.emplace_back(value_after(first_event, 1));
	tasks.emplace_back(value_after(second_event, 2));
	tasks.emplace_back(return_value(3));

	auto results = async::start(async::when_all(std::move(tasks)));
	ASSERT_TRUE(first_event.is_awaited());
	ASSERT_TRUE(second_event.is_awaited());

	second_event.resume();
	first_event.resume();
	ASSERT_EQ(results.get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_async, when_all_of_vector_rethrows_exception)
{
	std::vector<async::task<int>> tasks;
	tasks.emplace_back(return_value(1));
	tasks.emplace_back(value_or_throw(2, true));

	ASSERT_THROW(static_cast<void>(async::sync_wait(async::when_all(std::move(tasks)))), std::runtime_error);
}

TEST_F(test_async, when_all_of_empty_vector_finishes_at_once)
{
	auto results = async::start(async::when_all(std::vector<async::task<int>>{}));
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::ready);
	ASSERT_TRUE(results.get().empty());
}

TEST_F(test_async, when_all_of_void_vector_runs_every_task)
{
	bool first_flag = false;
	bool second_flag = false;
	std::vector<async::task<>> tasks;
	tasks.emplace_back(set_flag(first_flag));
	tasks.emplace_back(set_flag(second_flag));
	async::sync_wait(async::when_all(std::move(tasks)));

	ASSERT_TRUE(first_flag);
	ASSERT_TRUE(second_flag);
}

#if defined(JANECEKVIT_HAS_JTHREAD)

TEST_F(test_async, schedule_continues_on_pool_thread)
{
	sync_thread_pool pool(1);
	auto pool_thread = pool.add_waitable_task([]()
		{
			return std::this_thread::get_id();
		});

	auto resumed_on = async::start(thread_after_schedule(pool));
	ASSERT_TRUE(finishes(resumed_on));
	ASSERT_EQ(resumed_on.get(), pool_thread.get());
}

TEST_F(test_async, run_on_calls_function_on_pool_thread)
{
	sync_thread_pool pool(1);
	auto pool_thread = pool.add_waitable_task([]()
		{
			return std::this_thread::get_id();
		});

	auto called_on = async::start(async::run_on(pool, []()
		{
			return std::this_thread::get_id();
		}));
	ASSERT_TRUE(finishes(called_on));
	ASSERT_EQ(called_on.get(), pool_thread.get());
}

TEST_F(test_async, run_on_runs_function_without_result)
{
	bool called = false;
	sync_thread_pool pool(1);
	std::future<void> finished = async::start(async::run_on(pool, [&called]()
		{
			called = true;
		}));
	ASSERT_TRUE(finishes(finished));

	finished.get();
	ASSERT_TRUE(called);
}

TEST_F(test_async, run_on_stores_exception_of_function)
{
	sync_thread_pool pool(1);
	auto result = async::start(async::run_on(pool, []() -> int
		{
			throw std::runtime_error("failed");
		}));
	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, when_all_runs_pool_tasks_at_the_same_time)
{
	rendezvous meeting(2);
	sync_thread_pool pool(2);
	auto results = async::start(async::when_all(meet_on_pool(pool, meeting), meet_on_pool(pool, meeting)));
	ASSERT_TRUE(finishes(results));
	ASSERT_EQ(results.get(), std::make_tuple(true, true));
}

TEST_F(test_async, spawned_tasks_run_at_the_same_time_before_they_are_awaited)
{
	rendezvous meeting(2);
	sync_thread_pool pool(2);
	auto met = async::start(meet_twice_on_pool_through_spawn(pool, meeting));
	ASSERT_TRUE(finishes(met));
	ASSERT_TRUE(met.get());
}

TEST_F(test_async, throw_if_stop_requested_throws_only_after_stop)
{
	std::stop_source source;
	ASSERT_NO_THROW(async::throw_if_stop_requested(source.get_token()));

	source.request_stop();
	ASSERT_THROW(async::throw_if_stop_requested(source.get_token()), async::operation_canceled);
}

TEST_F(test_async, task_stops_at_its_check_after_stop_is_requested)
{
	manual_event event;
	std::stop_source source;
	auto result = async::start(value_unless_stopped(event, source.get_token()));
	ASSERT_TRUE(event.is_awaited());

	source.request_stop();
	event.resume();
	ASSERT_THROW(static_cast<void>(result.get()), async::operation_canceled);
}

TEST_F(test_async, run_on_calls_function_while_stop_is_not_requested)
{
	std::stop_source source;
	sync_thread_pool pool(1);
	auto result = async::start(async::run_on(
		pool, []()
		{
			return 5;
		},
		source.get_token()));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_on_skips_function_when_stop_was_requested_while_it_waited_in_queue)
{
	bool called = false;
	std::promise<void> release;
	auto released = release.get_future().share();
	std::stop_source source;
	sync_thread_pool pool(1);
	pool.add_task([released]()
		{
			released.wait();
		});

	auto result = async::start(async::run_on(
		pool, [&called]()
		{
			called = true;
		},
		source.get_token()));
	source.request_stop();
	release.set_value();

	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(result.get(), async::operation_canceled);
	ASSERT_FALSE(called);
}

TEST_F(test_async, coroutine_dropped_from_queue_by_clear_gets_operation_canceled)
{
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto result = async::start(thread_after_schedule(pool));
	pool.clear();
	release.set_value();

	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(static_cast<void>(result.get()), async::operation_canceled);
}

TEST_F(test_async, coroutine_dropped_by_clear_continues_on_thread_that_called_clear)
{
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto canceled_on = async::start(thread_of_cancellation_after_schedule(pool));
	pool.clear();
	release.set_value();

	ASSERT_TRUE(finishes(canceled_on));
	ASSERT_EQ(canceled_on.get(), std::this_thread::get_id());
}

TEST_F(test_async, schedule_awaited_again_after_it_was_dropped_continues_on_pool_thread)
{
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto resumed_on = async::start(thread_after_schedule_repeated_on_cancellation(pool));
	pool.clear();
	release.set_value();
	auto pool_thread = pool.add_waitable_task([]()
		{
			return std::this_thread::get_id();
		});

	ASSERT_TRUE(finishes(resumed_on));
	ASSERT_EQ(resumed_on.get(), pool_thread.get());
}

TEST_F(test_async, run_on_dropped_by_clear_does_not_call_function)
{
	bool called = false;
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto result = async::start(async::run_on(pool, [&called]()
		{
			called = true;
		}));
	pool.clear();
	release.set_value();

	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(result.get(), async::operation_canceled);
	ASSERT_FALSE(called);
}

#endif // defined(JANECEKVIT_HAS_JTHREAD)

} // namespace
} // namespace framework_tests
