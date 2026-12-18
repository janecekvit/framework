#include "janecekvit/synchronization/concurrent.h"

#include "examples.h"

#include <iostream>
#include <string>
#include <thread>
#include <typeindex>
#include <typeinfo>
#include <vector>

using namespace janecekvit::synchronization;

namespace
{
template <class _Owner>
concept records_locks = requires(const _Owner& owner) { owner.get_exclusive_lock_details(); };

void write_one_map_from_four_threads()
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

	const auto scope = hits.concurrent();
	std::cout << "four writers: index was hit " << scope->at("index") << " times\n";
}

void share_one_map_between_copies()
{
	concurrent::unordered_map<std::string, int> hits;
	const concurrent::unordered_map<std::string, int> shared_copy = hits;

	hits.exclusive()->emplace("index", 1);
	hits.exclusive()->emplace("about", 1);
	std::cout << "copy: shares the map and sees " << shared_copy.concurrent()->size() << " pages\n";
}

void own_a_resource_without_tracking()
{
	static_assert(!records_locks<concurrent::resource_owner_release<std::vector<int>>>);

	concurrent::resource_owner_release<std::vector<int>> queue;
	queue.exclusive()->emplace_back(1);
	std::cout << "resource_owner_release: " << queue.concurrent()->size() << " item, no lock details exist\n";
}

void own_a_resource_with_tracking_always_on()
{
	static_assert(records_locks<concurrent::resource_owner_debug<std::vector<int>>>);

	concurrent::resource_owner_debug<std::vector<int>> queue;

	auto writer = queue.exclusive();
	writer->emplace_back(1);

	const auto details = queue.get_exclusive_lock_details();
	std::cout << "resource_owner_debug: writer recorded at line " << details->Location.line() << ", resource type recorded: " << details->ResourceType.has_value() << '\n';
}

void own_a_resource_with_tracking_switched_at_run_time()
{
	concurrent::resource_owner_runtime<std::vector<int>> queue;

	{
		auto writer = queue.exclusive();
		writer->emplace_back(1);
		std::cout << "resource_owner_runtime, tracking off: writer recorded: " << queue.get_exclusive_lock_details().has_value() << '\n';
	}

	lock_tracking_runtime::set_logging_callback([](const lock_information& information, const void*)
		{
			std::cout << "  callback: lock taken at line " << information.Location.line() << ", it guards the vector: " << (information.ResourceType == std::type_index(typeid(std::vector<int>))) << '\n';
		});
	lock_tracking_runtime::enable_tracking();

	{
		auto writer = queue.exclusive();
		writer->emplace_back(2);
		std::cout << "resource_owner_runtime, tracking on: writer recorded: " << queue.get_exclusive_lock_details().has_value() << '\n';
	}

	lock_tracking_runtime::disable_tracking();
	lock_tracking_runtime::clear_logging_callback();
}
} // namespace

void examples::run_concurrent()
{
	std::cout << std::boolalpha;

	write_one_map_from_four_threads();
	share_one_map_between_copies();
	own_a_resource_without_tracking();
	own_a_resource_with_tracking_always_on();
	own_a_resource_with_tracking_switched_at_run_time();
}
