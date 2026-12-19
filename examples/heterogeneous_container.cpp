#include "janecekvit/storage/heterogeneous_container.h"

#include "examples.h"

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

struct menu_item
{
	int version = 0;
	std::string title;
};

struct trace_id
{
	std::string value;
};

struct timeout
{
	int seconds = 0;
};

void register_version_1(storage::heterogeneous_container<>& contributions)
{
	contributions.emplace(menu_item{ 1, "Orders" }, menu_item{ 1, "Export to CSV" });
	contributions.emplace<order_created>(1, [](order& placed)
		{
			placed.total += 10;
			std::cout << "  version 1 adds shipping: " << placed.total << '\n';
		});
}

void register_version_2(storage::heterogeneous_container<>& contributions)
{
	contributions.emplace(menu_item{ 2, "Export to PDF" });
	contributions.emplace<order_created>(2, [](order& placed)
		{
			placed.total -= 20;
			std::cout << "  version 2 takes a discount: " << placed.total << '\n';
		});
}

void run_application(const storage::heterogeneous_container<>& contributions)
{
	for (const auto& item : contributions.values<menu_item>())
		std::cout << "menu: " << item.title << '\n';

	order placed{ 100 };
	std::cout << "order_created: " << contributions.size<order_created>() << " callbacks\n";
	contributions.call_all<order_created>(placed);

	std::cout << "order_cancelled: " << contributions.size<order_cancelled>() << " callbacks\n";
	contributions.call_all<order_cancelled>(placed);
}

void collect_contributions_of_versions()
{
	storage::heterogeneous_container<> contributions;

	std::cout << "-- version 1\n";
	register_version_1(contributions);
	run_application(contributions);

	std::cout << "-- version 1 and 2\n";
	register_version_2(contributions);
	run_application(contributions);

	std::cout << "-- version 1 removed\n";
	const auto from_version_1 = [](const auto& contribution)
	{
		return contribution.version == 1;
	};
	contributions.erase_if<menu_item>(from_version_1);
	contributions.erase_if<order_created>(from_version_1);
	run_application(contributions);
}

void write_log(const storage::heterogeneous_container<>& context, const std::string& text)
{
	if (const auto* trace = context.find<trace_id>())
		std::cout << '[' << trace->value << "] ";
	std::cout << text;
	if (const auto* limit = context.find<timeout>())
		std::cout << ", timeout " << limit->seconds << " s";
	std::cout << '\n';
}

void carry_context_of_request()
{
	std::cout << "-- context of a request\n";
	storage::heterogeneous_container<> context;
	write_log(context, "request without a context");

	context.set<trace_id>(trace_id{ "7f3a" });
	context.set<timeout>(timeout{ 30 });
	write_log(context, "request from the gateway");

	context.set<timeout>(timeout{ 5 });
	write_log(context, "request with a shorter timeout");
}
} // namespace

void examples::run_heterogeneous_container()
{
	collect_contributions_of_versions();
	carry_context_of_request();
}
