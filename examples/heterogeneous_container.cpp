#include "janecekvit/storage/heterogeneous_container.h"

#include "examples.h"

#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <utility>

using namespace janecekvit;

namespace
{
struct order
{
	int total = 0;
};

struct order_created : std::function<void(order&)>
{
	order_created(int registered_by, std::function<void(order&)> callback)
		: function(std::move(callback))
		, version(registered_by)
	{
	}

	int version = 0;
};

struct order_cancelled : std::function<void(order&)>
{
	using function::function;
};

void register_version_1(storage::heterogeneous_container<>& hooks)
{
	hooks.emplace<order_created>(1, [](order& placed)
		{
			placed.total += 10;
			std::cout << "  version 1 adds shipping: " << placed.total << '\n';
		});
	hooks.emplace(8080, std::string("shop.local"));
}

void register_version_2(storage::heterogeneous_container<>& hooks)
{
	hooks.emplace<order_created>(2, [](order& placed)
		{
			placed.total -= 20;
			std::cout << "  version 2 takes a discount: " << placed.total << '\n';
		});
	hooks.emplace(std::string("backup.local"));
}

void run_application(const storage::heterogeneous_container<>& hooks)
{
	order placed{ 100 };

	std::cout << "order_created: " << hooks.size<order_created>() << " callbacks\n";
	hooks.call_all<order_created>(placed);

	std::cout << "order_cancelled: " << hooks.size<order_cancelled>() << " callbacks\n";
	hooks.call_all<order_cancelled>(placed);

	std::cout << "total: " << placed.total << '\n';
}
} // namespace

void examples::run_heterogeneous_container()
{
	storage::heterogeneous_container<> hooks;

	register_version_1(hooks);
	run_application(hooks);

	register_version_2(hooks);
	run_application(hooks);

	const auto removed = hooks.erase_if<order_created>([](const order_created& callback)
		{
			return callback.version == 1;
		});
	std::cout << "removed callbacks of version 1: " << removed << '\n';
	run_application(hooks);

	std::cout << "port: " << hooks.first<int>() << '\n';
	for (const auto& host : hooks.get<std::string>())
		std::cout << "host: " << host.get() << '\n';
	std::cout << "second host: " << hooks.get<std::string>(1) << '\n';

	try
	{
		static_cast<void>(hooks.first<float>());
	}
	catch (const std::exception&)
	{
		std::cout << "asking for the first float throws, none is stored\n";
	}
}
