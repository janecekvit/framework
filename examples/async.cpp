#include "janecekvit/thread/async.h"

#include "examples.h"

#include <cstddef>
#include <functional>
#include <future>
#include <iostream>
#include <latch>
#include <set>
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

class network
{
public:
	void get(std::string address, std::function<void(std::string)> on_response)
	{
		_waiting.emplace_back(std::move(address), std::move(on_response));
	}

	[[nodiscard]] std::size_t waiting_requests() const noexcept
	{
		return _waiting.size();
	}

	void deliver_responses()
	{
		for (const auto& [address, on_response] : std::exchange(_waiting, {}))
			on_response("content of " + address);
	}

private:
	std::vector<std::pair<std::string, std::function<void(std::string)>>> _waiting;
};

async::task<std::string> download(network& source, std::string address)
{
	async::completion_source<std::string> response;
	auto content = response.get_task();
	source.get(std::move(address), [response = std::move(response)](std::string received) mutable
		{
			response.set_value(std::move(received));
		});

	co_return co_await std::move(content);
}

async::task<std::string> build_page(network& source)
{
	auto news = async::spawn(download(source, "news"));
	auto weather = async::spawn(download(source, "weather"));
	std::cout << "spawn: requests that wait at once, with no thread for either: " << source.waiting_requests() << '\n';

	const std::string first = co_await std::move(news);
	const std::string second = co_await std::move(weather);
	co_return first + ", " + second;
}

void wait_for_a_network_with_spawn()
{
	network source;
	std::future<std::string> page = async::start(build_page(source));
	source.deliver_responses();
	std::cout << "spawn: co_await gave the results of both: " << page.get() << '\n';
}

void finish_a_task_from_a_callback_with_completion_source()
{
	network source;
	std::future<std::string> content = async::start(download(source, "news"));
	std::cout << "completion_source: requests that wait for the callback of the network: " << source.waiting_requests() << '\n';

	source.deliver_responses();
	std::cout << "completion_source: the callback finished the task with: " << content.get() << '\n';

	std::future<std::string> dropped;
	{
		network closed;
		dropped = async::start(download(closed, "weather"));
	}

	try
	{
		static_cast<void>(dropped.get());
	}
	catch (const async::operation_canceled& error)
	{
		std::cout << "completion_source: a callback destroyed without a call ended the task with: " << error.what() << '\n';
	}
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
	std::cout << "run: the function runs beside the caller before it is awaited\n";

	const int computed = 8;
	const int from_function = co_await std::move(running);
	co_return computed + from_function;
}

int multiply(int first, int second)
{
	return first * second;
}

void compute_on_another_thread_with_run()
{
	std::cout << "run: a function called with the arguments that follow it: " << async::sync_wait(async::run(multiply, 6, 7)) << '\n';

	const int total = async::sync_wait(compute_beside_a_running_function());
	std::cout << "run: co_await gave the result of the function: " << total << '\n';
}

void start_a_coroutine_on_another_thread_with_run()
{
	const std::thread::id caller = std::this_thread::get_id();
	const auto [quotient, on_another_thread] = async::sync_wait(async::run([caller]() -> async::task<std::pair<int, bool>>
		{
			const int value = co_await divide(84, 2);
			co_return std::pair{ value, std::this_thread::get_id() != caller };
		}));
	std::cout << "run: a lambda that is a coroutine started on another thread: " << on_another_thread << '\n';
	std::cout << "run: the task it awaited there gave: " << quotient << '\n';
}

void share_a_few_threads_with_run_and_a_pool()
{
	constexpr int functions = 6;
	sync_thread_pool pool(2);
	std::vector<async::spawned_task<std::thread::id>> running;
	for (int i = 0; i < functions; ++i)
	{
		running.emplace_back(async::run(pool, []
			{
				return std::this_thread::get_id();
			}));
	}

	const std::vector<std::thread::id> threads = async::sync_wait(async::when_all(std::move(running)));
	const std::set<std::thread::id> distinct_threads(threads.begin(), threads.end());
	std::cout << "run with a pool: " << threads.size() << " functions shared the threads of the pool: " << (distinct_threads.size() <= pool.pool_size()) << '\n';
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

async::task<std::thread::id> thread_after_schedule(sync_thread_pool& pool)
{
	co_await pool.schedule();
	co_return std::this_thread::get_id();
}

void move_a_coroutine_to_the_pool()
{
	sync_thread_pool pool(1);
	const std::thread::id of_pool = async::sync_wait(async::run(pool, []
		{
			return std::this_thread::get_id();
		}));
	const std::thread::id of_coroutine = async::sync_wait(thread_after_schedule(pool));
	std::cout << "schedule: the coroutine itself moved to the thread of the pool: " << (of_coroutine == of_pool) << '\n';
}

async::task<int> count_batches(sync_thread_pool& pool, std::stop_token token)
{
	int batches = 0;
	while (batches < 3)
	{
		if (token.stop_requested())
			throw async::operation_canceled{};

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
	wait_for_a_network_with_spawn();
	finish_a_task_from_a_callback_with_completion_source();
	compute_on_another_thread_with_run();
	start_a_coroutine_on_another_thread_with_run();
	share_a_few_threads_with_run_and_a_pool();
	run_tasks_together_with_when_all();
	move_a_coroutine_to_the_pool();
	cancel_a_task_through_a_stop_token();
	cancel_a_queued_coroutine_with_clear();
}
