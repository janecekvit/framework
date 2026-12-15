#include <gtest/gtest.h>
#include "janecekvit/compatibility/compiler_support.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/extensions/extension_method.h"
#include "janecekvit/synchronization/lock_owner.h"
#include "janecekvit/tracing/trace.h"
#include "janecekvit/utility/finally.h"
#include "janecekvit/utility/lazy.h"

#include <chrono>
#include <format>
#include <future>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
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
using narrow_scope = tracing::trace_scope<std::string>;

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

struct returns_wide_string
{
	std::wstring operator()() const
	{
		return L"lazy";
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

void let_steady_clock_advance()
{
	const auto start = std::chrono::steady_clock::now();
	while (std::chrono::steady_clock::now() == start)
	{
	}
}

int function_calls = 0;

int count_function_call()
{
	return ++function_calls;
}

template <class _Arg>
concept loggable = requires(narrow_trace& trace, _Arg&& argument) { trace.log(tracing::level::debug, "{}", std::forward<_Arg>(argument)); };

template <class _Arg>
concept wide_loggable = requires(wide_trace& trace, _Arg&& argument) { trace.log(tracing::level::debug, L"{}", std::forward<_Arg>(argument)); };

template <class _Arg>
concept scope_loggable = requires(const narrow_scope& scope, _Arg&& argument) { scope.log("{}", std::forward<_Arg>(argument)); };

template <class _Signature>
struct format_parameter;

template <class _Class, class _Format, class... _Args>
struct format_parameter<void (_Class::*)(tracing::level, _Format, _Args...)>
{
	using type = _Format;
};

template <class _Class, class _Format, class... _Args>
struct format_parameter<void (_Class::*)(_Format, _Args...) const>
{
	using type = _Format;
};

template <class... _Args>
using trace_log_format = typename format_parameter<decltype(&narrow_trace::log<_Args...>)>::type;

template <class... _Args>
using scope_log_format = typename format_parameter<decltype(&narrow_scope::log<_Args...>)>::type;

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

TEST_F(test_trace, QueueOfTraceReportsNoLockEvent)
{
	int lock_events = 0;
	const auto clear_callback = utility::make_finally([]()
		{
			synchronization::lock_tracking_enabled::clear_logging_callback();
		});

	synchronization::lock_tracking_enabled::set_logging_callback(
		[&lock_events](const synchronization::lock_information&, const void*)
		{
			++lock_events;
		});

	{
		narrow_trace trace;
		trace.log(tracing::level::debug, "first");
		std::ignore = trace.get_next_trace();
	}

	ASSERT_EQ(lock_events, 0);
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

TEST_F(test_trace, DisabledScopeSkipsGuardedBlock)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int block_runs = 0;

	if (auto scope = trace.scope(tracing::level::debug))
	{
		++block_runs;
		scope.log("{}", block_runs);
	}

	ASSERT_EQ(block_runs, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, DisabledScopeCallsNoLazyArgument)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int calls = 0;
	const auto scope = trace.scope(tracing::level::debug);

	scope.log("{}", [&]
		{
			return ++calls;
		});

	ASSERT_EQ(calls, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, ScopeKeepsLevelDecisionMadeWhenItWasStarted)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::info);
	trace.disable();

	scope.log("written");

	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, ScopeWritesEachLineAsItsOwnEvent)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::info);

	scope.log("first {}", 1);
	scope.log("second {}", 2);

	auto first = trace.get_next_trace();
	auto second = trace.get_next_trace();
	ASSERT_TRUE(first.has_value());
	ASSERT_TRUE(second.has_value());
	ASSERT_EQ(first->data(), "first 1");
	ASSERT_EQ(second->data(), "second 2");
}

TEST_F(test_trace, ScopeEventCarriesLevelOfItsScope)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::notice);

	scope.log("line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->line_level(), tracing::level::notice);
}

TEST_F(test_trace, ScopeEventCarriesTimeFromScopeStartToLogCall)
{
	narrow_trace trace;
	const auto before_start = std::chrono::steady_clock::now();
	const auto scope = trace.scope(tracing::level::info);
	const auto after_start = std::chrono::steady_clock::now();
	let_steady_clock_advance();
	const auto before_log = std::chrono::steady_clock::now();

	scope.log("measured");

	const auto after_log = std::chrono::steady_clock::now();
	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_GE(written->duration().count(), (before_log - after_start).count());
	ASSERT_LE(written->duration().count(), (after_log - before_start).count());
}

TEST_F(test_trace, EveryLineOfScopeIsMeasuredFromItsStart)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::info);
	const auto after_start = std::chrono::steady_clock::now();

	let_steady_clock_advance();
	scope.log("first");
	let_steady_clock_advance();
	const auto before_second = std::chrono::steady_clock::now();
	scope.log("second");

	auto first = trace.get_next_trace();
	auto second = trace.get_next_trace();
	ASSERT_TRUE(first.has_value());
	ASSERT_TRUE(second.has_value());
	ASSERT_GE(second->duration().count(), (before_second - after_start).count());
}

TEST_F(test_trace, LineWrittenByLogHasZeroDuration)
{
	narrow_trace trace;

	trace.log(tracing::level::info, "line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->duration().count(), 0);
}

#ifndef __APPLE__
TEST_F(test_trace, ScopeEventCarriesCallSiteOfItsOwnLine)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::info);

	const auto first_line = std::source_location::current().line() + 1;
	scope.log("first");
	scope.log("second");

	auto first = trace.get_next_trace();
	auto second = trace.get_next_trace();
	ASSERT_TRUE(first.has_value());
	ASSERT_TRUE(second.has_value());
	ASSERT_EQ(first->source_location().line(), first_line);
	ASSERT_EQ(second->source_location().line(), first_line + 1);
}
#endif

TEST_F(test_trace, ScopeIsSubjectOfExtensionMethod)
{
	narrow_trace trace;
	const extensions::extension_method log_summary{ [](const narrow_scope& scope)
		{
			scope.log("summary");
		} };

	if (auto scope = trace.scope(tracing::level::info))
		scope | log_summary;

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

TEST_F(test_trace, TraceWithoutTextTypeIsWide)
{
	const bool trace_is_wide = std::is_same_v<tracing::trace<>, wide_trace>;
	const bool scope_is_wide = std::is_same_v<tracing::trace_scope<>, tracing::trace_scope<std::wstring>>;

	ASSERT_TRUE(trace_is_wide);
	ASSERT_TRUE(scope_is_wide);
}

TEST_F(test_trace, WideTraceFormatsWideTextAndLazyResult)
{
	wide_trace trace;
	const std::wstring user = L"alice";

	trace.log(tracing::level::info, L"{} {} {}", user, L"literal", returns_wide_string{});

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), L"alice literal lazy");
}

TEST_F(test_trace, WideTraceRejectsNarrowText)
{
	ASSERT_FALSE(wide_loggable<std::string&>);
	ASSERT_FALSE(wide_loggable<std::string_view>);
	ASSERT_FALSE(wide_loggable<const char (&)[5]>);
	ASSERT_FALSE(wide_loggable<returns_string>);
}

TEST_F(test_trace, NarrowTraceRejectsWideText)
{
	ASSERT_FALSE(loggable<std::wstring&>);
	ASSERT_FALSE(loggable<const wchar_t(&)[5]>);
	ASSERT_FALSE(loggable<returns_wide_string>);
}

TEST_F(test_trace, WideTraceWritesTextOfExceptionFromLazyArgument)
{
	wide_trace trace;

	ASSERT_NO_THROW(trace.log(tracing::level::info, L"{}", []() -> int
		{
			throw std::runtime_error("lazy failure");
		}));

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_NE(written->data().find(L"Unexpected exception: lazy failure"), std::wstring::npos);
}

TEST_F(test_trace, EventCarriesLevelThreadTimeAndCallSite)
{
	narrow_trace trace;
	const auto before = std::chrono::system_clock::now();

	[[maybe_unused]] const auto call_line = std::source_location::current().line() + 1;
	trace.log(tracing::level::notice, "located");

	const auto after = std::chrono::system_clock::now();
	[[maybe_unused]] const auto test_location = std::source_location::current();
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

TEST_F(test_trace, ScopeLogChecksFormatAtCompileTime)
{
	const bool accepts_matching_count = accepts_text<scope_log_format<int, int>, two_placeholders>;
	const bool accepts_missing_argument = accepts_text<scope_log_format<int>, two_placeholders>;
	const bool accepts_text_as_decimal = accepts_text<scope_log_format<returns_string>, decimal_placeholder>;

	ASSERT_TRUE(accepts_matching_count);
	ASSERT_FALSE(accepts_missing_argument);
	ASSERT_FALSE(accepts_text_as_decimal);
}

TEST_F(test_trace, LogAcceptsLazyTemporaryThatIsNotTriviallyCopyable)
{
	ASSERT_TRUE(loggable<returns_stored_text>);
	ASSERT_TRUE(loggable<utility::lazy_action<returns_stored_text>>);
}

TEST_F(test_trace, ScopeLogAcceptsCheapAndLazyArguments)
{
	ASSERT_TRUE(scope_loggable<int>);
	ASSERT_TRUE(scope_loggable<std::string&>);
	ASSERT_TRUE(scope_loggable<returns_string>);
}

TEST_F(test_trace, ScopeLogRejectsUnformattableAndCostlyArguments)
{
	ASSERT_FALSE(scope_loggable<no_formatter&>);
	ASSERT_FALSE(scope_loggable<returns_nothing>);
	ASSERT_FALSE(scope_loggable<std::string>);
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

TEST_F(test_trace, FullQueueDropsOldestEvent)
{
	narrow_trace trace;
	trace.set_queue_limit(2);

	trace.log(tracing::level::info, "first");
	trace.log(tracing::level::info, "second");
	trace.log(tracing::level::info, "third");
	const auto oldest = trace.get_next_trace();

	ASSERT_EQ(trace.dropped_events(), 1u);
	ASSERT_TRUE(oldest.has_value());
	ASSERT_EQ(oldest->data(), "second");
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, QueueWithoutRoomDropsEveryEvent)
{
	narrow_trace trace;
	trace.set_queue_limit(0);

	trace.log(tracing::level::info, "first");

	ASSERT_EQ(trace.dropped_events(), 1u);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

#if defined(JANECEKVIT_HAS_JTHREAD)
TEST_F(test_trace, RequestedStopEndsWaitForNextTrace)
{
	narrow_trace trace;
	std::stop_source stop;
	auto waiting = std::async(std::launch::async, [&trace, token = stop.get_token()]
		{
			return trace.get_next_trace_wait(token).has_value();
		});

	stop.request_stop();

	ASSERT_EQ(waiting.wait_for(10s), std::future_status::ready);
	ASSERT_FALSE(waiting.get());
}

TEST_F(test_trace, WaitWithStopTokenReturnsQueuedEvent)
{
	narrow_trace trace;
	std::stop_source stop;
	trace.log(tracing::level::info, "queued");
	stop.request_stop();

	const auto event = trace.get_next_trace_wait(stop.get_token());

	ASSERT_TRUE(event.has_value());
	ASSERT_EQ(event->data(), "queued");
}
#endif

} // namespace framework_tests

#endif
