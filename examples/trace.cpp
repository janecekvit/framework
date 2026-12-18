#include "examples.h"
#include "janecekvit/compatibility/compiler_support.h"

#include <iostream>

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/tracing/trace.h"

#include <string>

using namespace janecekvit;

namespace
{
std::string build_report()
{
	std::cout << "building the report\n";
	return "3 users, 1 error";
}
} // namespace

void examples::run_trace()
{
	tracing::trace<std::string> tracer;
	tracer.set_level(tracing::level::info);

	const int user_id = 42;
	tracer.log(tracing::level::info, "User {} logged in", user_id);
	tracer.log(tracing::level::debug, "Report: {}", []
		{
			return build_report();
		});

	if (auto scope = tracer.scope(tracing::level::debug))
	{
		const std::string report = build_report();
		scope.log("Report of {} characters: {}", report.size(), report);
	}

	const int request_id = 7;
	const auto request_scope = tracer.scope(tracing::level::info);
	request_scope.log("Request {} loaded", request_id);
	request_scope.log("Request {} processed", request_id);

	constexpr auto verbose = static_cast<tracing::level>(225);
	tracer.set_level(verbose);
	tracer.log(verbose, "Report: {}", []
		{
			return build_report();
		});

	while (const auto event = tracer.get_next_trace())
		std::cout << "severity " << static_cast<int>(tracing::to_syslog_severity(event->line_level())) << ": " << event->data() << '\n';
}

#else

void examples::run_trace()
{
	std::cout << "tracing needs std::format, which this standard library does not have\n";
}

#endif
