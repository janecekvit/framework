#include "examples.h"
#include "janecekvit/compatibility/compiler_support.h"

#include <iostream>

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/tracing/trace.h"

#include <string>
#include <utility>

using namespace janecekvit;

namespace
{
class console_trace : public tracing::trace<std::string>
{
public:
	explicit console_trace(std::string channel)
		: _channel(std::move(channel))
	{
	}

protected:
	void _process(event&& written) override
	{
		std::cout << "trace of " << _channel << ": " << written.data() << '\n';
	}

	bool _accepts(tracing::level line_level) const override
	{
		return line_level <= tracing::level::notice;
	}

private:
	std::string _channel;
};

std::string build_report()
{
	std::cout << "building the report\n";
	return "3 users, 1 error";
}

void read_lines_of_queued_trace()
{
	tracing::queued_trace<std::string> tracer;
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
		std::cout << "queued_trace: severity " << static_cast<int>(tracing::to_syslog_severity(event->line_level())) << ": " << event->data() << '\n';
}

void write_lines_into_own_trace()
{
	console_trace network_trace("network");
	console_trace disk_trace("disk");

	network_trace.log(tracing::level::notice, "Connected in {} ms", 12);
	disk_trace.log(tracing::level::info, "Cache of {} files loaded", 340);
	disk_trace.log(tracing::level::error, "Disk {} is full", 'C');

	const int request_id = 7;
	tracing::trace<std::string>* optional_trace = nullptr;
	tracing::log(optional_trace, tracing::level::error, "Nobody listens to request {}", request_id);
	optional_trace = &network_trace;
	tracing::log(optional_trace, tracing::level::notice, "Somebody listens to request {}", request_id);
}
} // namespace

void examples::run_trace()
{
	read_lines_of_queued_trace();
	write_lines_into_own_trace();
}

#else

void examples::run_trace()
{
	std::cout << "tracing needs std::format, which this standard library does not have\n";
}

#endif
