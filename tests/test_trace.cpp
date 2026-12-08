#include <gtest/gtest.h>
#include "janecekvit/compatibility/compiler_support.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/tracing/trace.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <source_location>
#include <string>
#include <thread>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
namespace
{
enum class trace_priority
{
	warning,
	verbose
};
} // namespace

class test_trace : public ::testing::Test
{
};

TEST_F(test_trace, TestTrace)
{
	tracing::trace<std::wstring, trace_priority> trace;

	const auto warning_line = std::source_location::current().line() + 1;
	tracing::trace_event warning_event{ trace_priority::warning, L"ANO: {}", true };
	trace.create(std::move(warning_event));

	const auto verbose_line = std::source_location::current().line() + 1;
	trace.create(tracing::trace_event{ trace_priority::verbose, L"NE: {}", false });

	ASSERT_EQ(trace.size(), size_t{ 2 });
	auto first_event = trace.get_next_trace();
	auto second_event = trace.get_next_trace();
	ASSERT_EQ(trace.size(), size_t{ 0 });

	ASSERT_TRUE(first_event.has_value());
	ASSERT_TRUE(second_event.has_value());

	auto& first = *first_event;
	auto& second = *second_event;

	trace_priority priority = first;
	std::thread::id thread_id = first;
	std::source_location location = first;
	std::wstring data = first;

	const auto test_location = std::source_location::current();

	ASSERT_EQ(priority, trace_priority::warning);
	ASSERT_EQ(thread_id, std::this_thread::get_id());
#ifndef __APPLE__
	ASSERT_STREQ(location.file_name(), test_location.file_name());
	ASSERT_STREQ(location.function_name(), test_location.function_name());
	ASSERT_EQ(location.line(), warning_line);
#endif
	ASSERT_EQ(data, L"ANO: true"s);

	ASSERT_EQ(second.priority(), trace_priority::verbose);
	ASSERT_EQ(second.thread_id(), std::this_thread::get_id());
#ifndef __APPLE__
	ASSERT_STREQ(second.source_location().file_name(), test_location.file_name());
	ASSERT_STREQ(second.source_location().function_name(), test_location.function_name());
	ASSERT_EQ(second.source_location().line(), verbose_line);
#endif
	ASSERT_EQ(second.data(), L"NE: false"s);

	ASSERT_FALSE(trace.get_next_trace().has_value());
}

TEST_F(test_trace, TestTraceWait)
{
	tracing::trace<std::wstring, trace_priority> trace;

	std::thread producer([&trace]()
		{
			trace.create(tracing::trace_event{ trace_priority::warning, L"Delayed event: {}", 42 });
		});

	auto received = trace.get_next_trace_wait();

	producer.join();

	ASSERT_EQ(received.data(), L"Delayed event: 42"s);
	ASSERT_EQ(received.priority(), trace_priority::warning);
}

TEST_F(test_trace, TestTraceWaitFor)
{
	tracing::trace<std::wstring, trace_priority> trace;

	auto timed_out = trace.get_next_trace_wait_for(std::chrono::milliseconds(0));

	ASSERT_FALSE(timed_out.has_value());

	trace.create(tracing::trace_event{ trace_priority::verbose, L"Timed event: {}", true });

	auto received = trace.get_next_trace_wait_for(std::chrono::milliseconds(200));

	ASSERT_TRUE(received.has_value());
	ASSERT_EQ(received->data(), L"Timed event: true"s);
	ASSERT_EQ(received->priority(), trace_priority::verbose);
}

TEST_F(test_trace, TestEventTypeIsNameable)
{
	tracing::trace<std::wstring, trace_priority> trace;
	trace.create(tracing::trace_event{ trace_priority::warning, L"Named event: {}", 1 });

	std::optional<tracing::trace<std::wstring, trace_priority>::event> received = trace.get_next_trace();

	ASSERT_TRUE(received.has_value());
	ASSERT_EQ(received->data(), L"Named event: 1"s);
}

TEST_F(test_trace, TestEventImplicitConversionKeepsData)
{
	tracing::trace<std::wstring, trace_priority> trace;
	trace.create(tracing::trace_event{ trace_priority::warning, L"Kept event: {}", 1 });
	auto received = trace.get_next_trace_wait();

	std::wstring converted = std::move(received);

	ASSERT_EQ(received.data(), converted);
}

TEST_F(test_trace, TestEventExplicitConversionMovesData)
{
	tracing::trace<std::wstring, trace_priority> trace;
	trace.create(tracing::trace_event{ trace_priority::warning, L"Moved event: {}", 1 });
	auto received = trace.get_next_trace_wait();

	std::wstring moved = static_cast<std::wstring&&>(std::move(received));

	ASSERT_EQ(moved, L"Moved event: 1"s);
}

} // namespace framework_tests

#endif
