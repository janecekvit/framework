#include "examples.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <string_view>
#include <utility>

namespace
{
using example = std::pair<std::string_view, void (*)()>;

constexpr std::array all_examples{
	example("async", examples::run_async),
	example("cloneable", examples::run_cloneable),
	example("concurrent", examples::run_concurrent),
	example("exception", examples::run_exception),
	example("extension_method", examples::run_extension_method),
	example("heterogeneous_container", examples::run_heterogeneous_container),
	example("lock_owner", examples::run_lock_owner),
	example("mirrored", examples::run_mirrored),
	example("not_null_ptr", examples::run_not_null_ptr),
	example("parameter_pack", examples::run_parameter_pack),
	example("property", examples::run_property),
	example("resource_wrapper", examples::run_resource_wrapper),
	example("signal", examples::run_signal),
	example("sync_thread_pool", examples::run_sync_thread_pool),
	example("trace", examples::run_trace),
	example("wait_for_multiple_signals", examples::run_wait_for_multiple_signals),
};
} // namespace

int main(int argument_count, char* arguments[])
{
	if (argument_count < 2)
	{
		for (const auto& [name, run] : all_examples)
		{
			std::cout << "== " << name << '\n';
			run();
		}

		return 0;
	}

	const std::string_view wanted = arguments[1];
	const auto found = std::ranges::find(all_examples, wanted, &example::first);
	if (found == all_examples.end())
	{
		std::cerr << "unknown example '" << wanted << "', the examples are:";
		for (const auto& [name, run] : all_examples)
			std::cerr << ' ' << name;

		std::cerr << '\n';
		return 1;
	}

	found->second();
	return 0;
}
