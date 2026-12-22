#include "janecekvit/thread/async.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <coroutine>
#include <cstddef>
#include <functional>
#include <future>
#include <gtest/gtest.h>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using namespace janecekvit::thread;

namespace consumer
{
struct result
{
	int value = 0;
};

template <class _T>
void start(_T&&);
} // namespace consumer

namespace framework_tests
{
namespace
{
constexpr std::chrono::seconds no_wait{ 0 };

class manual_event : public std::suspend_always
{
public:
	void await_suspend(std::coroutine_handle<> awaiting) noexcept
	{
		_awaiting = awaiting;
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

async::task<std::thread::id> thread_after_result(async::spawned_task<int> running)
{
	static_cast<void>(co_await std::move(running));
	co_return std::this_thread::get_id();
}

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

async::task<> set_flag_on_thread(async::details::async_threads& threads, bool& flag)
{
	co_await threads.schedule();
	flag = true;
}

int subtract(int minuend, int subtrahend)
{
	return minuend - subtrahend;
}

class scheduler_without_threads
{
	struct schedule_awaiter : std::suspend_always
	{
		void await_suspend(std::coroutine_handle<>) const
		{
			throw std::system_error(std::make_error_code(std::errc::resource_unavailable_try_again));
		}
	};

public:
	[[nodiscard]] schedule_awaiter schedule() const noexcept
	{
		return {};
	}
};

class scheduler_on_calling_thread
{
public:
	[[nodiscard]] constexpr std::suspend_never schedule() const noexcept
	{
		return {};
	}
};

struct function_call
{
	std::thread::id called_on;
	std::thread::id continued_on;
	long owners_of_capture = 0;
	bool failed = false;
};

async::task<function_call> await_function(async::spawned_task<std::thread::id> running, const std::shared_ptr<int>& capture)
{
	function_call call;
	try
	{
		call.called_on = co_await std::move(running);
	}
	catch (const std::runtime_error&)
	{
		call.failed = true;
	}

	call.owners_of_capture = capture.use_count();
	call.continued_on = std::this_thread::get_id();
	co_return call;
}

#if defined(JANECEKVIT_HAS_JTHREAD)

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

#endif

class value_built_when_told
{
public:
	explicit value_built_when_told(int number) noexcept
		: _number(number)
	{
	}

	value_built_when_told(std::promise<void>& building, const std::future<void>& told_to_fail)
	{
		building.set_value();
		told_to_fail.wait();
		throw std::runtime_error("value refused");
	}

	[[nodiscard]] int number() const noexcept
	{
		return _number;
	}

private:
	int _number = 0;
};

class value_counting_moves
{
public:
	explicit value_counting_moves(int& moves) noexcept
		: _moves(&moves)
	{
	}

	value_counting_moves(const value_counting_moves&) = delete;
	value_counting_moves& operator=(const value_counting_moves&) = delete;
	value_counting_moves& operator=(value_counting_moves&&) = delete;
	~value_counting_moves() = default;

	value_counting_moves(value_counting_moves&& other) noexcept
		: _moves(other._moves)
	{
		++*_moves;
	}

private:
	int* _moves = nullptr;
};

template <class _Function>
concept runs = requires(_Function function) { async::run(function); };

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

TEST_F(test_async, completion_source_gives_value_set_before_its_task_is_awaited)
{
	async::completion_source<int> source;
	ASSERT_TRUE(source.set_value(5));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, set_value_of_completion_source_continues_coroutine_that_awaits_its_task)
{
	async::completion_source<int> source;
	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::timeout);

	ASSERT_TRUE(source.set_value(5));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, completion_source_rethrows_exception_set_before_its_task_is_awaited)
{
	async::completion_source<int> source;
	ASSERT_TRUE(source.set_exception(std::make_exception_ptr(std::runtime_error("failed"))));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, set_exception_of_completion_source_continues_coroutine_that_awaits_its_task)
{
	async::completion_source<int> source;
	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::timeout);

	ASSERT_TRUE(source.set_exception(std::make_exception_ptr(std::runtime_error("failed"))));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, completion_source_passes_move_only_value)
{
	async::completion_source<std::unique_ptr<int>> source;
	auto result = async::start(source.get_task());
	ASSERT_TRUE(source.set_value(std::make_unique<int>(7)));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(*result.get(), 7);
}

TEST_F(test_async, completion_source_builds_value_from_arguments)
{
	async::completion_source<std::string> source;
	ASSERT_TRUE(source.set_value(std::size_t{ 3 }, 'a'));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), "aaa");
}

TEST_F(test_async, completion_source_of_void_finishes_its_task)
{
	async::completion_source<> source;
	auto finished = async::start(source.get_task());
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::timeout);

	ASSERT_TRUE(source.set_value());
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::ready);
	ASSERT_NO_THROW(finished.get());
}

TEST_F(test_async, first_value_of_completion_source_stays_and_later_results_are_refused)
{
	async::completion_source<int> source;
	ASSERT_TRUE(source.set_value(1));
	ASSERT_FALSE(source.set_value(2));
	ASSERT_FALSE(source.set_exception(std::make_exception_ptr(std::runtime_error("failed"))));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 1);
}

TEST_F(test_async, first_exception_of_completion_source_stays_and_later_value_is_refused)
{
	async::completion_source<int> source;
	ASSERT_TRUE(source.set_exception(std::make_exception_ptr(std::runtime_error("failed"))));
	ASSERT_FALSE(source.set_value(2));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, copy_of_completion_source_finishes_the_same_task)
{
	async::completion_source<int> source;
	auto copy = source;
	auto result = async::start(source.get_task());

	ASSERT_TRUE(copy.set_value(5));
	ASSERT_FALSE(source.set_value(6));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, only_one_result_set_to_completion_source_at_the_same_time_wins)
{
	constexpr int setters = 4;
	std::vector<async::completion_source<int>> sources(10000);
	std::vector<int> winner_of(sources.size(), -1);
	std::atomic<std::size_t> wins{ 0 };
	rendezvous all_ready(setters);
	std::vector<std::thread> threads;
	for (int setter = 0; setter < setters; ++setter)
	{
		threads.emplace_back([&all_ready, &winner_of, &wins, sources, setter]() mutable
			{
				if (!all_ready.arrive_and_wait())
					return;

				for (std::size_t i = 0; i < sources.size(); ++i)
				{
					if (sources[i].set_value(setter))
					{
						winner_of[i] = setter;
						++wins;
					}
				}
			});
	}

	for (auto& thread : threads)
		thread.join();

	ASSERT_EQ(wins.load(), sources.size());
	for (std::size_t i = 0; i < sources.size(); ++i)
	{
		auto result = async::start(sources[i].get_task());
		ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
		ASSERT_EQ(result.get(), winner_of[i]);
	}
}

TEST_F(test_async, task_of_completion_source_is_canceled_when_last_copy_is_destroyed_without_result)
{
	std::optional<async::completion_source<int>> source(std::in_place);
	std::optional<async::completion_source<int>> copy(source);
	auto result = async::start(source->get_task());

	source.reset();
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::timeout);

	copy.reset();
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_THROW(static_cast<void>(result.get()), async::operation_canceled);
}

TEST_F(test_async, result_of_completion_source_stays_after_last_copy_is_destroyed)
{
	std::optional<async::completion_source<int>> source(std::in_place);
	auto task = source->get_task();
	ASSERT_TRUE(source->set_value(5));
	source.reset();

	auto result = async::start(std::move(task));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, completion_source_has_no_result_after_set_value_that_threw)
{
	const std::string text = "ab";
	async::completion_source<std::string> source;
	ASSERT_THROW(source.set_value(text, text.size() + 1), std::out_of_range);
	ASSERT_TRUE(source.set_value(text, std::size_t{ 1 }));

	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), "b");
}

TEST_F(test_async, value_set_while_another_value_fails_to_build_is_kept)
{
	async::completion_source<value_built_when_told> source;
	std::promise<void> building;
	std::promise<void> fail;
	auto building_started = building.get_future();
	auto failing = std::async(std::launch::async, [&source, &building, told_to_fail = fail.get_future()]()
		{
			static_cast<void>(source.set_value(building, told_to_fail));
		});
	const auto building_reached = finishes(building_started);
	auto taking = std::async(std::launch::async, [&source]()
		{
			return source.set_value(5);
		});
	fail.set_value();

	ASSERT_TRUE(building_reached);
	ASSERT_TRUE(finishes(taking));
	ASSERT_TRUE(taking.get());
	ASSERT_THROW(failing.get(), std::runtime_error);
	auto result = async::start(source.get_task());
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get().number(), 5);
}

TEST_F(test_async, set_value_that_loses_keeps_its_argument)
{
	async::completion_source<std::unique_ptr<int>> source;
	ASSERT_TRUE(source.set_value(std::make_unique<int>(1)));

	auto kept = std::make_unique<int>(2);
	ASSERT_FALSE(source.set_value(std::move(kept)));
	ASSERT_NE(kept, nullptr);
}

TEST_F(test_async, set_value_builds_result_without_moving_it)
{
	int moves = 0;
	async::completion_source<value_counting_moves> source;
	ASSERT_TRUE(source.set_value(moves));
	ASSERT_EQ(moves, 0);
}

TEST_F(test_async, moved_from_completion_source_reports_missing_state)
{
	async::completion_source<int> source;
	const auto taken = std::move(source);

	ASSERT_THROW(std::ignore = source.set_value(5), std::future_error);
	ASSERT_THROW(std::ignore = source.set_exception(std::make_exception_ptr(std::runtime_error("failed"))), std::future_error);
	ASSERT_THROW(static_cast<void>(source.get_task()), std::future_error);
}

TEST_F(test_async, completion_source_takes_result_after_its_task_was_discarded)
{
	async::completion_source<int> source;
	std::ignore = source.get_task();
	ASSERT_TRUE(source.set_value(5));
}

TEST_F(test_async, completion_source_refuses_second_task)
{
	async::completion_source<int> source;
	std::ignore = source.get_task();

	ASSERT_THROW(static_cast<void>(source.get_task()), std::future_error);
}

TEST_F(test_async, copy_of_completion_source_refuses_second_task)
{
	async::completion_source<int> source;
	const auto copy = source;
	std::ignore = source.get_task();

	ASSERT_THROW(static_cast<void>(copy.get_task()), std::future_error);
}

TEST_F(test_async, task_of_completion_source_finishes_after_second_task_was_refused)
{
	async::completion_source<int> source;
	auto result = async::start(source.get_task());
	ASSERT_THROW(static_cast<void>(source.get_task()), std::future_error);

	ASSERT_TRUE(source.set_value(5));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, coroutine_awaiting_completion_source_continues_on_thread_that_set_the_result)
{
	async::completion_source<int> source;
	auto resumed_on = async::start(thread_after_result(source.get_task()));

	std::thread::id setting_thread;
	std::thread setter([&source, &setting_thread]()
		{
			setting_thread = std::this_thread::get_id();
			source.set_value(1);
		});
	setter.join();

	ASSERT_EQ(resumed_on.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(resumed_on.get(), setting_thread);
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

TEST_F(test_async, run_calls_function_on_another_thread)
{
	auto called_on = async::start(async::run([]()
		{
			return std::this_thread::get_id();
		}));
	ASSERT_TRUE(finishes(called_on));
	ASSERT_NE(called_on.get(), std::this_thread::get_id());
}

TEST_F(test_async, run_runs_function_without_result)
{
	bool called = false;
	std::future<void> finished = async::start(async::run([&called]()
		{
			called = true;
		}));
	ASSERT_TRUE(finishes(finished));

	finished.get();
	ASSERT_TRUE(called);
}

TEST_F(test_async, run_stores_exception_of_function)
{
	auto result = async::start(async::run([]() -> int
		{
			throw std::runtime_error("failed");
		}));
	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, run_passes_arguments_to_function_in_order)
{
	auto result = async::start(async::run(subtract, 5, 2));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 3);
}

TEST_F(test_async, run_passes_move_only_argument)
{
	auto result = async::start(async::run(
		[](std::unique_ptr<int> value)
		{
			return *value;
		},
		std::make_unique<int>(5)));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_passes_argument_wrapped_in_ref_by_reference)
{
	int value = 1;
	auto finished = async::start(async::run(
		[](int& changed)
		{
			changed = 2;
		},
		std::ref(value)));
	ASSERT_TRUE(finishes(finished));

	finished.get();
	ASSERT_EQ(value, 2);
}

TEST_F(test_async, run_starts_function_before_it_is_awaited)
{
	std::promise<void> called;
	auto call_reported = called.get_future();
	auto running = async::run([&called]()
		{
			called.set_value();
		});

	ASSERT_TRUE(finishes(call_reported));
	async::sync_wait(std::move(running));
}

TEST_F(test_async, discarded_run_still_calls_function)
{
	auto called = std::make_shared<std::promise<void>>();
	auto call_reported = called->get_future();
	std::ignore = async::run([called]()
		{
			called->set_value();
			throw std::runtime_error("lost");
		});

	ASSERT_TRUE(finishes(call_reported));
}

TEST_F(test_async, run_runs_task_that_function_returns)
{
	auto result = async::start(async::run(return_value, 5));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_runs_task_without_result_that_function_returns)
{
	bool flag = false;
	std::future<void> finished = async::start(async::run(set_flag, std::ref(flag)));
	ASSERT_TRUE(finishes(finished));

	finished.get();
	ASSERT_TRUE(flag);
}

TEST_F(test_async, run_rethrows_exception_of_task_that_function_returns)
{
	auto result = async::start(async::run(value_or_throw, 1, true));
	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, task_that_function_returns_starts_on_thread_of_function)
{
	auto started_on = async::start(async::run([]() -> async::task<std::thread::id>
		{
			co_return std::this_thread::get_id();
		}));
	ASSERT_TRUE(finishes(started_on));
	ASSERT_NE(started_on.get(), std::this_thread::get_id());
}

TEST_F(test_async, run_awaits_running_task_that_function_returns)
{
	auto result = async::start(async::run([]()
		{
			return async::spawn(return_value(5));
		}));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, function_and_its_arguments_live_until_task_that_function_returns_has_finished)
{
	const auto capture = std::make_shared<int>(1);
	const auto argument = std::make_shared<int>(2);
	manual_event event;
	const scheduler_on_calling_thread scheduler;
	auto sum = async::start(async::details::call_on(
		scheduler, [owner = capture, &event](const std::shared_ptr<int>& added) -> async::task<int>
		{
			co_await event;
			co_return *owner + *added;
		},
		argument));
	ASSERT_TRUE(event.is_awaited());
	ASSERT_EQ(capture.use_count(), 2);
	ASSERT_EQ(argument.use_count(), 2);

	event.resume();
	ASSERT_EQ(sum.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(sum.get(), 3);
	ASSERT_EQ(capture.use_count(), 1);
	ASSERT_EQ(argument.use_count(), 1);
}

TEST_F(test_async, failure_to_start_thread_is_rethrown_where_result_is_awaited)
{
	bool called = false;
	const scheduler_without_threads scheduler;
	auto running = async::spawn(async::details::call_on(scheduler, [&called]()
		{
			called = true;
		}));

	ASSERT_THROW(async::sync_wait(std::move(running)), std::system_error);
	ASSERT_FALSE(called);
}

TEST_F(test_async, when_all_accepts_running_and_lazy_tasks_together)
{
	manual_event event;
	auto results = async::start(async::when_all(async::spawn(value_after(event, 1)), return_value(2)));
	ASSERT_TRUE(event.is_awaited());
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_EQ(results.get(), std::make_tuple(1, 2));
}

TEST_F(test_async, when_all_of_vector_accepts_running_tasks)
{
	manual_event event;
	std::vector<async::spawned_task<int>> running;
	running.emplace_back(async::spawn(value_after(event, 1)));
	running.emplace_back(async::spawn(return_value(2)));
	auto results = async::start(async::when_all(std::move(running)));
	ASSERT_EQ(results.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_EQ(results.get(), (std::vector<int>{ 1, 2 }));
}

TEST_F(test_async, when_all_of_vector_of_running_tasks_without_result_waits_for_them)
{
	manual_event event;
	bool flag = false;
	std::vector<async::spawned_task<>> running;
	running.emplace_back(async::spawn(set_flag_after(event, flag)));
	auto finished = async::start(async::when_all(std::move(running)));
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::timeout);

	event.resume();
	ASSERT_EQ(finished.wait_for(no_wait), std::future_status::ready);
}

TEST_F(test_async, when_all_runs_functions_of_run_at_the_same_time)
{
	rendezvous meeting(2);
	const auto meet = [&meeting]()
	{
		return meeting.arrive_and_wait();
	};

	auto results = async::start(async::when_all(async::run(meet), async::run(meet)));
	ASSERT_TRUE(finishes(results));
	ASSERT_EQ(results.get(), std::make_tuple(true, true));
}

TEST_F(test_async, owner_of_async_threads_waits_for_them_in_its_destructor)
{
	bool finished = false;
	{
		async::details::async_threads threads;
		static_cast<void>(async::start(set_flag_on_thread(threads, finished)));
	}

	ASSERT_TRUE(finished);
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

TEST_F(test_async, run_with_pool_calls_function_on_pool_thread)
{
	sync_thread_pool pool(1);
	auto pool_thread = pool.add_waitable_task([]()
		{
			return std::this_thread::get_id();
		});

	auto called_on = async::start(async::run(pool, []()
		{
			return std::this_thread::get_id();
		}));
	ASSERT_TRUE(finishes(called_on));
	ASSERT_EQ(called_on.get(), pool_thread.get());
}

TEST_F(test_async, run_with_pool_passes_copy_of_argument_made_before_it_returns)
{
	std::string text = "original";
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto result = async::start(async::run(
		pool, [](const std::string& value)
		{
			return value;
		},
		text));
	text = "changed";
	release.set_value();

	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), "original");
}

TEST_F(test_async, run_with_pool_runs_function_without_result)
{
	bool called = false;
	sync_thread_pool pool(1);
	std::future<void> finished = async::start(async::run(pool, [&called]()
		{
			called = true;
		}));
	ASSERT_TRUE(finishes(finished));

	finished.get();
	ASSERT_TRUE(called);
}

TEST_F(test_async, run_with_pool_stores_exception_of_function)
{
	sync_thread_pool pool(1);
	auto result = async::start(async::run(pool, []() -> int
		{
			throw std::runtime_error("failed");
		}));
	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(static_cast<void>(result.get()), std::runtime_error);
}

TEST_F(test_async, run_with_pool_starts_task_that_function_returns_on_pool_thread)
{
	sync_thread_pool pool(1);
	auto pool_thread = pool.add_waitable_task([]()
		{
			return std::this_thread::get_id();
		});

	auto started_on = async::start(async::run(pool, []() -> async::task<std::thread::id>
		{
			co_return std::this_thread::get_id();
		}));
	ASSERT_TRUE(finishes(started_on));
	ASSERT_EQ(started_on.get(), pool_thread.get());
}

TEST_F(test_async, coroutine_awaiting_unfinished_run_continues_on_thread_of_function)
{
	const auto capture = std::make_shared<int>(1);
	std::promise<void> release;
	sync_thread_pool pool(1);
	auto running = async::run(pool, [released = release.get_future().share()]()
		{
			released.wait();
			return std::this_thread::get_id();
		});
	auto result = async::start(await_function(std::move(running), capture));
	release.set_value();

	ASSERT_TRUE(finishes(result));
	const function_call call = result.get();
	ASSERT_EQ(call.continued_on, call.called_on);
}

TEST_F(test_async, coroutine_awaiting_finished_run_continues_on_its_own_thread)
{
	const auto capture = std::make_shared<int>(1);
	sync_thread_pool pool(1);
	auto running = async::run(pool, []()
		{
			return std::this_thread::get_id();
		});
	const auto queue_passed = pool.add_waitable_task([]()
		{
		});
	ASSERT_TRUE(finishes(queue_passed));

	auto result = async::start(await_function(std::move(running), capture));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get().continued_on, std::this_thread::get_id());
}

TEST_F(test_async, captures_of_function_are_destroyed_before_its_result_arrives)
{
	const auto capture = std::make_shared<int>(1);
	std::promise<void> release;
	sync_thread_pool pool(1);
	auto running = async::run(pool, [capture, released = release.get_future().share()]()
		{
			released.wait();
			return std::this_thread::get_id();
		});
	auto result = async::start(await_function(std::move(running), capture));
	release.set_value();

	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get().owners_of_capture, 1);
}

TEST_F(test_async, captures_of_function_are_destroyed_before_its_exception_arrives)
{
	const auto capture = std::make_shared<int>(1);
	std::promise<void> release;
	sync_thread_pool pool(1);
	auto running = async::run(pool, [capture, released = release.get_future().share()]() -> std::thread::id
		{
			released.wait();
			throw std::runtime_error("failed");
		});
	auto result = async::start(await_function(std::move(running), capture));
	release.set_value();

	ASSERT_TRUE(finishes(result));
	const function_call call = result.get();
	ASSERT_TRUE(call.failed);
	ASSERT_EQ(call.owners_of_capture, 1);
}

TEST_F(test_async, destructor_of_pool_calls_queued_function_of_run)
{
	std::promise<void> release;
	auto released = release.get_future().share();
	std::optional<async::spawned_task<int>> queued;
	{
		sync_thread_pool pool(1);
		pool.add_task([released]()
			{
				released.wait();
			});
		queued = async::run(pool, []()
			{
				return 5;
			});
		release.set_value();
	}

	auto result = async::start(std::move(*queued));
	ASSERT_EQ(result.wait_for(no_wait), std::future_status::ready);
	ASSERT_EQ(result.get(), 5);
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

TEST_F(test_async, run_with_pool_calls_function_while_stop_is_not_requested)
{
	std::stop_source source;
	sync_thread_pool pool(1);
	auto result = async::start(async::run(
		pool, []()
		{
			return 5;
		},
		source.get_token()));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_with_pool_skips_function_when_stop_was_requested_while_it_waited_in_queue)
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

	auto result = async::start(async::run(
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

TEST_F(test_async, run_calls_function_while_stop_is_not_requested)
{
	std::stop_source source;
	auto result = async::start(async::run(
		[]()
		{
			return 5;
		},
		source.get_token()));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_skips_function_when_stop_was_requested_before_the_call)
{
	bool called = false;
	std::stop_source source;
	source.request_stop();

	auto result = async::start(async::run(
		[&called]()
		{
			called = true;
		},
		source.get_token()));

	ASSERT_TRUE(finishes(result));
	ASSERT_THROW(result.get(), async::operation_canceled);
	ASSERT_FALSE(called);
}

TEST_F(test_async, run_passes_token_to_function_that_takes_it)
{
	std::stop_source source;
	source.request_stop();
	auto stopped = async::start(async::run(
		[](const std::stop_token& token)
		{
			return token.stop_requested();
		},
		source.get_token()));
	ASSERT_TRUE(finishes(stopped));
	ASSERT_TRUE(stopped.get());
}

TEST_F(test_async, run_with_token_runs_task_that_function_returns)
{
	std::stop_source source;
	auto result = async::start(async::run(
		[]()
		{
			return return_value(5);
		},
		source.get_token()));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, run_with_pool_and_token_runs_task_that_function_returns)
{
	std::stop_source source;
	sync_thread_pool pool(1);
	auto result = async::start(async::run(
		pool, []()
		{
			return return_value(5);
		},
		source.get_token()));
	ASSERT_TRUE(finishes(result));
	ASSERT_EQ(result.get(), 5);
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

TEST_F(test_async, run_with_pool_dropped_by_clear_does_not_call_function)
{
	bool called = false;
	std::promise<void> release;
	sync_thread_pool pool(1);
	pool.add_task([released = release.get_future().share()]()
		{
			released.wait();
		});

	auto result = async::start(async::run(pool, [&called]()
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

TEST_F(test_async, sync_wait_takes_task_of_constant_result)
{
	const auto answer = []() -> async::task<const int>
	{
		co_return 42;
	};

	ASSERT_EQ(async::sync_wait(answer()), 42);
}

TEST_F(test_async, function_with_result_that_cannot_be_copied_is_rejected)
{
	static_assert(runs<int& (*)()>);
	static_assert(runs<std::unique_ptr<int> (*)()>);
	static_assert(!runs<std::unique_ptr<int>& (*)()>);
}

TEST_F(test_async, function_of_same_name_beside_result_type_is_not_called)
{
	const auto give = []() -> async::task<consumer::result>
	{
		co_return consumer::result{ 5 };
	};

	ASSERT_EQ(async::sync_wait(give()).value, 5);
}

#if defined(JANECEKVIT_TEST_TASK_OF_REFERENCE_IS_REJECTED)
TEST_F(test_async, task_of_reference_is_rejected)
{
	ASSERT_NE(sizeof(async::task<int&>), std::size_t{ 0 });
}
#endif

#if defined(JANECEKVIT_TEST_COMPLETION_SOURCE_OF_REFERENCE_IS_REJECTED)
TEST_F(test_async, completion_source_of_reference_is_rejected)
{
	ASSERT_NE(sizeof(async::completion_source<int&>), std::size_t{ 0 });
}
#endif

} // namespace
} // namespace framework_tests
