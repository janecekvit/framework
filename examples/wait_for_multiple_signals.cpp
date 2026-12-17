#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include "examples.h"

#include <iostream>
#include <latch>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

using namespace janecekvit;

namespace
{
enum class request
{
	stop,
	reload,
	flush
};
} // namespace

void examples::run_wait_for_multiple_signals()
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

	std::cout << "handled in the order of the enum:";
	for (const std::string& name : handled)
		std::cout << ' ' << name;

	std::cout << '\n';
}
