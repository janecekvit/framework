#include "janecekvit/synchronization/mirrored.h"

#include "examples.h"

#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <unordered_map>

using namespace janecekvit::synchronization;

void examples::run_mirrored()
{
	using settings_map = std::unordered_map<std::string, int>;
	mirrored::resource_owner<settings_map> settings;
	settings.update([](settings_map& values)
		{
			values["timeout"] = 30;
		});

	std::atomic<bool> stop = false;
	std::atomic<int> reads = 0;
	std::thread reader([&]
		{
			while (!stop)
			{
				const int timeout = settings.read([](const settings_map& values)
					{
						return values.at("timeout");
					});
				if (timeout == 30 || timeout == 60)
					++reads;
			}
		});

	settings.update([](settings_map& values)
		{
			values["timeout"] = 60;
		});

	while (reads == 0)
		std::this_thread::yield();

	stop = true;
	reader.join();

	const int timeout = settings.read([](const settings_map& values)
		{
			return values.at("timeout");
		});
	std::cout << "timeout is " << timeout << ", the reader never waited for the writer\n";
}
