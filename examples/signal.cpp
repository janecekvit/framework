#include "janecekvit/synchronization/signal.h"

#include "examples.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>
#include <shared_mutex>
#include <thread>
#include <vector>

using namespace janecekvit;
using namespace std::chrono_literals;

namespace
{
void release_one_worker_with_a_semaphore()
{
	synchronization::signal<std::binary_semaphore> work_ready;
	std::atomic<int> jobs_done = 0;
	std::thread worker([&]
		{
			work_ready.wait();
			++jobs_done;
		});

	work_ready.signalize();
	worker.join();
	std::cout << "binary_semaphore, auto reset: one worker released, jobs done: " << jobs_done << '\n';
}

void keep_a_signal_for_a_late_waiter()
{
	synchronization::signal<std::binary_semaphore> work_ready;
	work_ready.signalize();

	const bool first = work_ready.wait_for(10s);
	const bool second = work_ready.wait_for(10ms);
	std::cout << "binary_semaphore, signal set before the wait: first wait got it: " << first << ", second wait got it: " << second << '\n';
}

void release_every_listener_with_a_manual_reset()
{
	synchronization::signal<std::condition_variable, true> shutdown;
	std::mutex shutdown_mutex;
	std::atomic<int> stopped = 0;
	std::vector<std::thread> listeners;
	for (int listener = 0; listener < 3; ++listener)
	{
		listeners.emplace_back([&]
			{
				std::unique_lock lock(shutdown_mutex);
				shutdown.wait(lock);
				++stopped;
			});
	}

	shutdown.signalize();
	for (auto& listener : listeners)
		listener.join();

	std::cout << "condition_variable, manual reset: every listener released: " << stopped << '\n';

	shutdown.reset();
	std::cout << "condition_variable, manual reset: set after reset: " << shutdown.is_signalized() << '\n';
}

void wait_under_a_shared_lock()
{
	synchronization::signal<std::condition_variable_any> settings_changed;
	std::shared_mutex settings_mutex;
	settings_changed.signalize();

	std::shared_lock lock(settings_mutex);
	const bool changed = settings_changed.wait_for(lock, 10s);
	std::cout << "condition_variable_any: waits with a shared lock, signal received: " << changed << '\n';
}
} // namespace

void examples::run_signal()
{
	std::cout << std::boolalpha;

	release_one_worker_with_a_semaphore();
	keep_a_signal_for_a_late_waiter();
	release_every_listener_with_a_manual_reset();
	wait_under_a_shared_lock();
}
