#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include "examples.h"

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <latch>
#include <mutex>
#include <optional>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

using namespace janecekvit;
using namespace std::chrono_literals;

namespace
{
enum class request
{
	stop,
	reload,
	flush
};

void serve_requests_until_stopped()
{
	synchronization::wait_for_multiple_signals<request, std::binary_semaphore> requests;
	requests.signalize(request::flush);
	requests.signalize(request::reload);

	std::vector<std::string> handled;
	std::latch both_handled(2);
	std::thread worker([&]
		{
			for (;;)
			{
				const request next = requests.wait();
				if (next == request::stop)
					return;

				handled.emplace_back(next == request::reload ? "reload" : "flush");
				both_handled.count_down();
			}
		});

	both_handled.wait();
	requests.signalize(request::stop);
	worker.join();

	std::cout << "binary_semaphore: handled in the order of the enum:";
	for (const std::string& name : handled)
		std::cout << ' ' << name;

	std::cout << '\n';
}

void give_up_after_a_timeout()
{
	synchronization::wait_for_multiple_signals<request, std::binary_semaphore> requests;
	const std::optional<request> nothing = requests.wait_for(10ms);
	std::cout << "binary_semaphore: nothing signaled, wait_for returns a request: " << nothing.has_value() << '\n';
}

void wait_with_a_condition_variable()
{
	synchronization::wait_for_multiple_signals<request, std::condition_variable> requests;
	std::mutex requests_mutex;
	requests.signalize(request::reload);

	std::unique_lock lock(requests_mutex);
	const std::optional<request> next = requests.wait_for(lock, 10s);
	std::cout << "condition_variable: waits with the caller's lock, got reload: " << (next == request::reload) << '\n';
}
} // namespace

void examples::run_wait_for_multiple_signals()
{
	std::cout << std::boolalpha;

	serve_requests_until_stopped();
	give_up_after_a_timeout();
	wait_with_a_condition_variable();
}
