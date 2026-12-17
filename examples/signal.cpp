#include "janecekvit/synchronization/signal.h"

#include "examples.h"

#include <atomic>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>
#include <thread>
#include <vector>

using namespace janecekvit;

void examples::run_signal()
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
	std::cout << "auto reset signal released one worker, jobs done: " << jobs_done << '\n';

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

	std::cout << "manual reset signal released every listener: " << stopped << '\n';

	shutdown.reset();
	std::cout << "after reset the signal is set: " << std::boolalpha << shutdown.is_signalized() << '\n';
}
