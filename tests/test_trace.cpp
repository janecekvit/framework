#include <gtest/gtest.h>
#include "janecekvit/compatibility/compiler_support.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/extensions/extension_method.h"
#include "janecekvit/tracing/trace.h"
#include "janecekvit/utility/lazy.h"

#include <chrono>
#include <format>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace std::chrono_literals;

namespace framework_tests
{
namespace
{
using narrow_trace = tracing::trace<std::string>;
using wide_trace = tracing::trace<std::wstring>;
using narrow_entry = tracing::trace_entry<std::string>;

constexpr int producer_count = 4;
constexpr int lines_per_producer = 100;
constexpr auto custom_verbose = static_cast<tracing::level>(225);
constexpr auto between_notice_and_info = static_cast<tracing::level>(140);

struct no_formatter
{
};

struct counted_value
{
	int* formats = nullptr;
};

struct printable_callable
{
	int* calls = nullptr;

	int operator()() const
	{
		return ++*calls;
	}
};

struct returns_int
{
	int operator()() const
	{
		return 1;
	}
};

struct returns_string
{
	std::string operator()() const
	{
		return "lazy";
	}
};

struct returns_no_formatter
{
	no_formatter operator()() const
	{
		return {};
	}
};

struct returns_nothing
{
	void operator()() const
	{
	}
};

struct counts_calls
{
	int calls = 0;

	int operator()()
	{
		return ++calls;
	}
};

struct returns_stored_text
{
	std::string text;

	std::string operator()() const
	{
		return text;
	}
};

static_assert(!std::is_trivially_copyable_v<returns_stored_text>);

int function_calls = 0;

int count_function_call()
{
	return ++function_calls;
}

template <class _Arg>
concept loggable = requires(narrow_trace& trace, _Arg&& argument) { trace.log(tracing::level::debug, "{}", std::forward<_Arg>(argument)); };

template <class _Arg>
concept entry_loggable = requires(narrow_entry& entry, _Arg&& argument) { entry.log("{}", std::forward<_Arg>(argument)); };

template <class _Trace>
concept logs_to_temporary_entry = requires(_Trace& trace) { trace.begin(tracing::level::debug).log("line"); };

template <class _Signature>
struct format_parameter;

template <class _Class, class _Format, class... _Args>
struct format_parameter<void (_Class::*)(tracing::level, _Format, _Args...)>
{
	using type = _Format;
};

template <class _Class, class _Format, class... _Args>
struct format_parameter<void (_Class::*)(_Format, _Args...) &>
{
	using type = _Format;
};

template <class... _Args>
using trace_log_format = typename format_parameter<decltype(&narrow_trace::log<_Args...>)>::type;

template <class... _Args>
using entry_log_format = typename format_parameter<decltype(&narrow_entry::log<_Args...>)>::type;

struct two_placeholders
{
	static constexpr char text[] = "{} {}";
};

struct decimal_placeholder
{
	static constexpr char text[] = "{:d}";
};

// A requires-expression does not evaluate its operands, so the consteval format check runs only inside a template argument.
template <class _Format, class _Text>
concept accepts_text = requires { typename std::bool_constant<(static_cast<void>(_Format(_Text::text)), true)>; };

class failing_trace : public narrow_trace
{
public:
	int attempts = 0;

protected:
	void _process(event&&) override
	{
		++attempts;
		throw std::runtime_error("sink failure");
	}
};

struct threshold_case
{
	tracing::level configured = tracing::level::debug;
	tracing::level line = tracing::level::debug;
	bool written = false;
};

struct syslog_case
{
	tracing::level line = tracing::level::debug;
	tracing::syslog_severity severity = tracing::syslog_severity::debug;
};
} // namespace
} // namespace framework_tests

template <>
struct std::formatter<framework_tests::counted_value, char> : std::formatter<std::string_view, char>
{
	auto format(const framework_tests::counted_value& value, std::format_context& context) const
	{
		++*value.formats;
		return std::formatter<std::string_view, char>::format("counted", context);
	}
};

template <>
struct std::formatter<framework_tests::printable_callable, char> : std::formatter<std::string_view, char>
{
	auto format(const framework_tests::printable_callable&, std::format_context& context) const
	{
		return std::formatter<std::string_view, char>::format("printed", context);
	}
};

namespace framework_tests
{
class test_trace : public ::testing::Test
{
};

class test_trace_threshold : public ::testing::TestWithParam<threshold_case>
{
};

class test_trace_syslog : public ::testing::TestWithParam<syslog_case>
{
};

TEST_P(test_trace_threshold, LineIsWrittenOnlyAtConfiguredLevelOrMoreImportantOne)
{
	narrow_trace trace;
	trace.set_level(GetParam().configured);

	trace.log(GetParam().line, "line");

	ASSERT_EQ(trace.size(), GetParam().written ? size_t{ 1 } : size_t{ 0 });
}

INSTANTIATE_TEST_SUITE_P(Levels, test_trace_threshold,
	::testing::Values(
		threshold_case{ tracing::level::info, tracing::level::debug, false },
		threshold_case{ tracing::level::info, tracing::level::info, true },
		threshold_case{ tracing::level::info, tracing::level::notice, true },
		threshold_case{ tracing::level::debug, tracing::level::debug, true },
		threshold_case{ tracing::level::debug, custom_verbose, false },
		threshold_case{ custom_verbose, custom_verbose, true },
		threshold_case{ custom_verbose, tracing::level::debug, true },
		threshold_case{ tracing::level::alert, tracing::level::critical, false },
		threshold_case{ tracing::level::emergency, tracing::level::alert, false },
		threshold_case{ tracing::level::emergency, tracing::level::emergency, true },
		threshold_case{ tracing::level::info, between_notice_and_info, true },
		threshold_case{ tracing::level::notice, between_notice_and_info, false },
		threshold_case{ between_notice_and_info, tracing::level::info, false },
		threshold_case{ between_notice_and_info, tracing::level::notice, true }));

TEST_P(test_trace_syslog, LevelMapsToSyslogSeverity)
{
	ASSERT_EQ(tracing::to_syslog_severity(GetParam().line), GetParam().severity);
}

INSTANTIATE_TEST_SUITE_P(Levels, test_trace_syslog,
	::testing::Values(
		syslog_case{ tracing::level::emergency, tracing::syslog_severity::emergency },
		syslog_case{ tracing::level::alert, tracing::syslog_severity::alert },
		syslog_case{ tracing::level::critical, tracing::syslog_severity::critical },
		syslog_case{ tracing::level::error, tracing::syslog_severity::error },
		syslog_case{ tracing::level::warning, tracing::syslog_severity::warning },
		syslog_case{ tracing::level::notice, tracing::syslog_severity::notice },
		syslog_case{ tracing::level::info, tracing::syslog_severity::info },
		syslog_case{ tracing::level::debug, tracing::syslog_severity::debug },
		syslog_case{ static_cast<tracing::level>(1), tracing::syslog_severity::alert },
		syslog_case{ between_notice_and_info, tracing::syslog_severity::info },
		syslog_case{ static_cast<tracing::level>(175), tracing::syslog_severity::debug },
		syslog_case{ custom_verbose, tracing::syslog_severity::debug },
		syslog_case{ static_cast<tracing::level>(255), tracing::syslog_severity::debug }));

TEST_F(test_trace, NewTraceWritesDebugLines)
{
	narrow_trace trace;

	trace.log(tracing::level::debug, "first");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::debug });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, NewTraceWritesNoLevelBeyondDebug)
{
	narrow_trace trace;

	trace.log(custom_verbose, "dropped");

	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, DisabledTraceWritesNoLevel)
{
	narrow_trace trace;
	trace.disable();

	trace.log(tracing::level::emergency, "dropped");

	ASSERT_EQ(trace.current_level(), std::nullopt);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, SetLevelAfterDisableWritesAgain)
{
	narrow_trace trace;
	trace.disable();
	trace.set_level(tracing::level::warning);

	trace.log(tracing::level::warning, "written");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::warning });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, DisabledLineSkipsLazyArgument)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int calls = 0;

	trace.log(tracing::level::debug, "{}", [&]
		{
			return ++calls;
		});

	ASSERT_EQ(calls, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, WrittenLineCallsLazyArgumentOnce)
{
	narrow_trace trace;
	int calls = 0;

	trace.log(tracing::level::debug, "calls {}", [&]
		{
			return ++calls;
		});

	auto written = trace.get_next_trace();
	ASSERT_EQ(calls, 1);
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "calls 1");
}

TEST_F(test_trace, LazyActionRunsOnlyForWrittenLine)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int calls = 0;
	auto action = utility::make_lazy([&]
		{
			return ++calls;
		});

	trace.log(tracing::level::debug, "{}", action);
	trace.log(tracing::level::info, "{}", action);

	ASSERT_EQ(calls, 1);
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, FormatterRunsOnlyForWrittenLine)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int formats = 0;
	const counted_value value{ &formats };

	trace.log(tracing::level::debug, "{}", value);
	trace.log(tracing::level::info, "{}", value);

	ASSERT_EQ(formats, 1);
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, CallableWithFormatterIsPrintedNotCalled)
{
	narrow_trace trace;
	int calls = 0;

	trace.log(tracing::level::info, "{}", printable_callable{ &calls });

	auto written = trace.get_next_trace();
	ASSERT_EQ(calls, 0);
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "printed");
}

TEST_F(test_trace, FunctionPointerIsCalledOnlyForWrittenLine)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	function_calls = 0;

	trace.log(tracing::level::debug, "{}", &count_function_call);
	trace.log(tracing::level::info, "{}", &count_function_call);

	auto written = trace.get_next_trace();
	ASSERT_EQ(function_calls, 1);
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "1");
}

TEST_F(test_trace, DisabledEntrySkipsGuardedBlock)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int block_runs = 0;

	if (auto entry = trace.begin(tracing::level::debug))
	{
		++block_runs;
		entry.log("{}", block_runs);
	}

	ASSERT_EQ(block_runs, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, DisabledEntryCallsNoLazyArgument)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int calls = 0;

	{
		auto entry = trace.begin(tracing::level::debug);
		entry.log("{}", [&]
			{
				return ++calls;
			});
	}

	ASSERT_EQ(calls, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, EntryKeepsLevelDecisionMadeWhenItWasBegun)
{
	narrow_trace trace;

	{
		auto entry = trace.begin(tracing::level::info);
		trace.disable();
		entry.log("written");
	}

	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, EntryWritesNothingBeforeItsScopeEnds)
{
	narrow_trace trace;
	size_t written_inside_scope = 1;

	{
		auto entry = trace.begin(tracing::level::info);
		entry.log("line");
		written_inside_scope = trace.size();
	}

	ASSERT_EQ(written_inside_scope, size_t{ 0 });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, EntryJoinsItsLinesIntoOneEvent)
{
	narrow_trace trace;

	if (auto entry = trace.begin(tracing::level::info))
	{
		entry.log("first {}", 1);
		entry.log("second {}", 2);
	}

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "first 1\nsecond 2");
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, EntryWithoutLinesWritesNoEvent)
{
	narrow_trace trace;

	{
		auto entry = trace.begin(tracing::level::info);
	}

	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, CommitStartsNewEventForLaterLines)
{
	narrow_trace trace;

	{
		auto entry = trace.begin(tracing::level::info);
		entry.log("first");
		entry.commit();
		entry.log("second");
	}

	auto first = trace.get_next_trace();
	auto second = trace.get_next_trace();
	ASSERT_TRUE(first.has_value());
	ASSERT_TRUE(second.has_value());
	ASSERT_EQ(first->data(), "first");
	ASSERT_EQ(second->data(), "second");
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, EntryWritesCollectedLinesWhenBlockThrows)
{
	narrow_trace trace;

	ASSERT_THROW(
		{
			auto entry = trace.begin(tracing::level::info);
			entry.log("before failure");
			throw std::runtime_error("block failure");
		},
		std::runtime_error);

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "before failure");
}

TEST_F(test_trace, CommitReportsFailureOfWrite)
{
	failing_trace trace;
	auto entry = trace.begin(tracing::level::info);
	entry.log("line");

	ASSERT_THROW(entry.commit(), std::runtime_error);
}

TEST_F(test_trace, EntryDestructorSwallowsFailureOfWrite)
{
	failing_trace trace;

	{
		auto entry = trace.begin(tracing::level::info);
		entry.log("line");
	}

	ASSERT_EQ(trace.attempts, 1);
}

TEST_F(test_trace, EntryEventCarriesLevelAndCallSiteOfBegin)
{
	narrow_trace trace;

	const auto begin_line = std::source_location::current().line() + 1;
	if (auto entry = trace.begin(tracing::level::notice))
		entry.log("located");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->line_level(), tracing::level::notice);
	ASSERT_EQ(written->source_location().line(), begin_line);
}

TEST_F(test_trace, EntryIsSubjectOfExtensionMethod)
{
	narrow_trace trace;
	const extensions::extension_method append_summary{ [](narrow_entry& entry)
		{
			entry.log("summary");
		} };

	if (auto entry = trace.begin(tracing::level::info))
		entry | append_summary;

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "summary");
}

TEST_F(test_trace, LazyArgumentsRunLeftToRight)
{
	narrow_trace trace;
	std::vector<int> order;

	trace.log(tracing::level::info, "{} {} {}", [&]
		{
			order.emplace_back(1);
			return 1;
		},
		[&]
		{
			order.emplace_back(2);
			return 2;
		},
		[&]
		{
			order.emplace_back(3);
			return 3;
		});

	ASSERT_EQ(order, (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_trace, ExceptionFromLazyArgumentBecomesLineText)
{
	narrow_trace trace;

	ASSERT_NO_THROW(trace.log(tracing::level::info, "{}", []() -> int
		{
			throw std::runtime_error("lazy failure");
		}));

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_NE(written->data().find("Unexpected exception: lazy failure"), std::string::npos);
}

TEST_F(test_trace, LazyArgumentsAfterThrowingOneAreSkipped)
{
	narrow_trace trace;
	int later_calls = 0;

	trace.log(tracing::level::info, "{} {}", []() -> int
		{
			throw std::runtime_error("lazy failure");
		},
		[&]
		{
			return ++later_calls;
		});

	ASSERT_EQ(later_calls, 0);
}

TEST_F(test_trace, WideTraceWidensNarrowStrings)
{
	wide_trace trace;
	const std::string user = "alice";

	trace.log(tracing::level::info, L"{} {} {}", user, "literal", returns_string{});

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), L"alice literal lazy");
}

TEST_F(test_trace, EventCarriesLevelThreadTimeAndCallSite)
{
	narrow_trace trace;
	const auto before = std::chrono::system_clock::now();

	const auto call_line = std::source_location::current().line() + 1;
	trace.log(tracing::level::notice, "located");

	const auto after = std::chrono::system_clock::now();
	const auto test_location = std::source_location::current();
	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->line_level(), tracing::level::notice);
	ASSERT_EQ(written->thread_id(), std::this_thread::get_id());
	ASSERT_LE(before, written->time());
	ASSERT_LE(written->time(), after);
#ifndef __APPLE__
	ASSERT_STREQ(written->source_location().file_name(), test_location.file_name());
	ASSERT_STREQ(written->source_location().function_name(), test_location.function_name());
	ASSERT_EQ(written->source_location().line(), call_line);
#endif
}

TEST_F(test_trace, EventDataOfTemporaryIsReturnedByValue)
{
	ASSERT_FALSE(std::is_reference_v<decltype(std::declval<narrow_trace::event>().data())>);
}

TEST_F(test_trace, LogAcceptsCheapAndLazyArguments)
{
	ASSERT_TRUE(loggable<int>);
	ASSERT_TRUE(loggable<std::string&>);
	ASSERT_TRUE(loggable<std::string_view>);
	ASSERT_TRUE(loggable<const char (&)[5]>);
	ASSERT_TRUE(loggable<returns_int>);
	ASSERT_TRUE(loggable<returns_string>);
	ASSERT_TRUE(loggable<counts_calls&>);
	ASSERT_TRUE(loggable<printable_callable>);
}

TEST_F(test_trace, LogRejectsUnformattableAndCostlyArguments)
{
	ASSERT_FALSE(loggable<no_formatter&>);
	ASSERT_FALSE(loggable<returns_no_formatter>);
	ASSERT_FALSE(loggable<returns_nothing>);
	ASSERT_FALSE(loggable<const counts_calls&>);
	ASSERT_FALSE(loggable<std::string>);
}

TEST_F(test_trace, LogChecksPlaceholderCountAtCompileTime)
{
	const bool accepts_matching_count = accepts_text<trace_log_format<int, int>, two_placeholders>;
	const bool accepts_missing_argument = accepts_text<trace_log_format<int>, two_placeholders>;

	ASSERT_TRUE(accepts_matching_count);
	ASSERT_FALSE(accepts_missing_argument);
}

TEST_F(test_trace, LogChecksFormatSpecificationAgainstLazyResult)
{
	const bool accepts_number_as_decimal = accepts_text<trace_log_format<returns_int>, decimal_placeholder>;
	const bool accepts_text_as_decimal = accepts_text<trace_log_format<returns_string>, decimal_placeholder>;

	ASSERT_TRUE(accepts_number_as_decimal);
	ASSERT_FALSE(accepts_text_as_decimal);
}

TEST_F(test_trace, EntryLogChecksFormatAtCompileTime)
{
	const bool accepts_matching_count = accepts_text<entry_log_format<int, int>, two_placeholders>;
	const bool accepts_missing_argument = accepts_text<entry_log_format<int>, two_placeholders>;
	const bool accepts_text_as_decimal = accepts_text<entry_log_format<returns_string>, decimal_placeholder>;

	ASSERT_TRUE(accepts_matching_count);
	ASSERT_FALSE(accepts_missing_argument);
	ASSERT_FALSE(accepts_text_as_decimal);
}

TEST_F(test_trace, LogAcceptsLazyTemporaryThatIsNotTriviallyCopyable)
{
	ASSERT_TRUE(loggable<returns_stored_text>);
	ASSERT_TRUE(loggable<utility::lazy_action<returns_stored_text>>);
}

TEST_F(test_trace, EntryLogAcceptsCheapAndLazyArguments)
{
	ASSERT_TRUE(entry_loggable<int>);
	ASSERT_TRUE(entry_loggable<std::string&>);
	ASSERT_TRUE(entry_loggable<returns_string>);
}

TEST_F(test_trace, EntryLogRejectsUnformattableAndCostlyArguments)
{
	ASSERT_FALSE(entry_loggable<no_formatter&>);
	ASSERT_FALSE(entry_loggable<returns_nothing>);
	ASSERT_FALSE(entry_loggable<std::string>);
}

TEST_F(test_trace, EntryLogNeedsNamedEntry)
{
	ASSERT_FALSE(logs_to_temporary_entry<narrow_trace>);
}

TEST_F(test_trace, TraceEntryCannotBeCopiedOrMoved)
{
	ASSERT_FALSE(std::is_copy_constructible_v<narrow_entry>);
	ASSERT_FALSE(std::is_move_constructible_v<narrow_entry>);
}

TEST_F(test_trace, ConsumerReceivesLinesFromSeveralProducers)
{
	narrow_trace trace;
	std::vector<std::thread> producers;
	for (int producer = 0; producer < producer_count; ++producer)
		producers.emplace_back([&trace, producer]
			{
				for (int line = 0; line < lines_per_producer; ++line)
					trace.log(tracing::level::info, "{} {}", producer, line);
			});

	int received = 0;
	while (received < producer_count * lines_per_producer && trace.get_next_trace_wait_for(10s).has_value())
		++received;

	for (auto& producer : producers)
		producer.join();

	ASSERT_EQ(received, producer_count * lines_per_producer);
}

} // namespace framework_tests

#endif
