#include "janecekvit/thread/async.h"

#include "examples.h"

#include <future>
#include <iostream>
#include <latch>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace janecekvit::thread;

namespace
{
async::task<int> answer(bool& started)
{
	started = true;
	co_return 21;
}

async::task<int> doubled_answer(bool& started)
{
	const int value = co_await answer(started);
	co_return value * 2;
}

void run_a_task_when_it_is_awaited()
{
	bool started = false;
	auto pending = doubled_answer(started);
	std::cout << "task: runs when the function is called: " << started << '\n';

	const int result = async::sync_wait(std::move(pending));
	std::cout << "task: sync_wait ran it and the task it awaits: " << result << '\n';
}

async::task<int> divide(int dividend, int divisor)
{
	if (divisor == 0)
		throw std::invalid_argument("division by zero");

	co_return dividend / divisor;
}

async::task<std::string> describe_division(int dividend, int divisor)
{
	try
	{
		const int quotient = co_await divide(dividend, divisor);
		co_return std::to_string(quotient);
	}
	catch (const std::invalid_argument& error)
	{
		co_return error.what();
	}
}

void catch_an_exception_of_an_awaited_task()
{
	std::cout << "task: co_await gives the result: " << async::sync_wait(describe_division(84, 2)) << '\n';
	std::cout << "task: co_await rethrows the exception: " << async::sync_wait(describe_division(84, 0)) << '\n';
}

async::task<int> square(sync_thread_pool& pool, int value)
{
	co_await pool.schedule();
	co_return value* value;
}

async::task<int> square_when_both_run(sync_thread_pool& pool, std::latch& both_running, int value)
{
	co_await pool.schedule();
	both_running.count_down();
	both_running.wait();
	co_return value* value;
}

void run_tasks_together_with_when_all()
{
	std::latch both_running(2);
	sync_thread_pool pool(2);

	const auto [first, second] = async::sync_wait(async::when_all(square_when_both_run(pool, both_running, 3), square_when_both_run(pool, both_running, 4)));
	std::cout << "when_all: two tasks ran on the pool at once, results in the order of the arguments: " << first << ' ' << second << '\n';

	std::vector<async::task<int>> squares;
	for (int value = 1; value <= 3; ++value)
		squares.emplace_back(square(pool, value));

	std::cout << "when_all: a vector of tasks gives a vector of results:";
	for (const int result : async::sync_wait(async::when_all(std::move(squares))))
		std::cout << ' ' << result;

	std::cout << '\n';
}

async::task<int> download(sync_thread_pool& pool, std::latch& moved_to_pool, std::thread::id& started_on)
{
	started_on = std::this_thread::get_id();
	co_await pool.schedule();
	moved_to_pool.count_down();
	co_return 42;
}

async::task<int> download_while_computing(sync_thread_pool& pool)
{
	std::latch download_on_pool(1);
	std::thread::id started_on;
	auto running = async::spawn(download(pool, download_on_pool, started_on));
	std::cout << "spawn: the task starts on the calling thread: " << (started_on == std::this_thread::get_id()) << '\n';

	download_on_pool.wait();
	std::cout << "spawn: its co_await pool.schedule() moved it to the pool, where it runs before it is awaited\n";

	const int computed = 8;
	const int downloaded = co_await std::move(running);
	co_return computed + downloaded;
}

void start_a_task_now_and_await_it_later()
{
	sync_thread_pool pool(1);
	const int total = async::sync_wait(download_while_computing(pool));
	std::cout << "spawn: co_await gave the result of the running task: " << total << '\n';
}

async::task<int> compute_beside_a_running_function()
{
	std::latch function_running(1);
	auto running = async::run([&function_running]
		{
			function_running.count_down();
			return 42;
		});

	function_running.wait();
	std::cout << "run: the function runs before it is awaited\n";

	const int computed = 8;
	const int from_function = co_await std::move(running);
	co_return computed + from_function;
}

int square_when_both_run(std::latch& both_running, int value)
{
	both_running.count_down();
	both_running.wait();
	return value * value;
}

void run_a_function_without_a_pool()
{
	const int total = async::sync_wait(compute_beside_a_running_function());
	std::cout << "run: co_await gave the result of the running function: " << total << '\n';

	std::latch both_running(2);
	const auto [first, second] = async::sync_wait(async::when_all(
		async::run([&both_running]
			{
				return square_when_both_run(both_running, 3);
			}),
		async::run([&both_running]
			{
				return square_when_both_run(both_running, 4);
			})));
	std::cout << "run: two functions ran at once on threads of their own, results in the order of the arguments: " << first << ' ' << second << '\n';
}

async::task<std::thread::id> thread_after_schedule(sync_thread_pool& pool)
{
	co_await pool.schedule();
	co_return std::this_thread::get_id();
}

void run_a_function_on_the_pool()
{
	sync_thread_pool pool(1);
	const std::thread::id of_function = async::sync_wait(async::run(pool, []
		{
			return std::this_thread::get_id();
		}));
	std::cout << "run with a pool: the function ran on a thread of the pool: " << (of_function != std::this_thread::get_id()) << '\n';

	const std::thread::id of_coroutine = async::sync_wait(thread_after_schedule(pool));
	std::cout << "schedule: the coroutine itself moved to that thread: " << (of_coroutine == of_function) << '\n';
}

async::task<int> count_batches(sync_thread_pool& pool, std::stop_token token)
{
	int batches = 0;
	while (batches < 3)
	{
		async::throw_if_stop_requested(token);
		const int counted = co_await async::run(pool, []
			{
				return 1;
			},
			token);

		batches += counted;
	}

	co_return batches;
}

void cancel_a_task_through_a_stop_token()
{
	sync_thread_pool pool(1);
	std::stop_source source;
	std::cout << "stop_token: without a stop the task counted its batches: " << async::sync_wait(count_batches(pool, source.get_token())) << '\n';

	source.request_stop();
	try
	{
		static_cast<void>(async::sync_wait(count_batches(pool, source.get_token())));
	}
	catch (const async::operation_canceled& error)
	{
		std::cout << "stop_token: after request_stop the task ended with: " << error.what() << '\n';
	}
}

void cancel_a_queued_coroutine_with_clear()
{
	std::latch worker_busy(1);
	std::latch release_worker(1);
	sync_thread_pool pool(1);
	pool.add_task([&]
		{
			worker_busy.count_down();
			release_worker.wait();
		});
	worker_busy.wait();

	std::future<int> queued = async::start(square(pool, 3));
	pool.clear();
	release_worker.count_down();

	try
	{
		static_cast<void>(queued.get());
	}
	catch (const async::operation_canceled& error)
	{
		std::cout << "clear: the coroutine dropped from the queue ended with: " << error.what() << '\n';
	}
}
} // namespace

void examples::run_async()
{
	std::cout << std::boolalpha;

	run_a_task_when_it_is_awaited();
	catch_an_exception_of_an_awaited_task();
	run_tasks_together_with_when_all();
	start_a_task_now_and_await_it_later();
	run_a_function_without_a_pool();
	run_a_function_on_the_pool();
	cancel_a_task_through_a_stop_token();
	cancel_a_queued_coroutine_with_clear();
}
