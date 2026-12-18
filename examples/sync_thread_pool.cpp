#include "janecekvit/thread/sync_thread_pool.h"

#include "examples.h"

#include <atomic>
#include <future>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace janecekvit;

void examples::run_sync_thread_pool()
{
	std::atomic<int> fired = 0;
	std::future<int> failing;

	{
		thread::sync_thread_pool pool(4);

		std::vector<std::future<int>> squares;
		for (int number = 1; number <= 5; ++number)
		{
			squares.push_back(pool.add_waitable_task([number]
				{
					return number * number;
				}));
		}

		int total = 0;
		for (auto& square : squares)
			total += square.get();

		std::cout << "sum of squares: " << total << '\n';

		failing = pool.add_waitable_task([]() -> int
			{
				throw std::runtime_error("task failed");
			});

		for (int task = 0; task < 10; ++task)
		{
			pool.add_task([&fired]
				{
					++fired;
				});
		}
	}

	std::cout << "the destructor ran every queued task: " << fired << '\n';

	try
	{
		static_cast<void>(failing.get());
	}
	catch (const std::exception& error)
	{
		std::cout << "the future outlives the pool and rethrows: " << error.what() << '\n';
	}
}
