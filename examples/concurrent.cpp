#include "janecekvit/synchronization/concurrent.h"

#include "examples.h"

#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace janecekvit::synchronization;

void examples::run_concurrent()
{
	concurrent::unordered_map<std::string, int> hits;

	std::vector<std::thread> workers;
	for (int worker = 0; worker < 4; ++worker)
	{
		workers.emplace_back([&hits]
			{
				for (int request = 0; request < 1000; ++request)
				{
					auto scope = hits.exclusive();
					++scope.get()["index"];
				}
			});
	}

	for (auto& worker : workers)
		worker.join();

	{
		const auto scope = hits.concurrent();
		std::cout << "index was hit " << scope->at("index") << " times\n";
	}

	const concurrent::unordered_map<std::string, int> shared_copy = hits;
	hits.exclusive()->emplace("about", 1);
	std::cout << "copy shares the map and sees " << shared_copy.concurrent()->size() << " pages\n";
}
