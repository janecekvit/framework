#include <gtest/gtest.h>
#include "janecekvit/compatibility/compiler_support.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/tracing/trace.h"
#include "janecekvit/utility/lazy.h"

#include <chrono>
#include <clocale>
#include <format>
#include <initializer_list>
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

constexpr int producer_count = 4;
constexpr int lines_per_producer = 100;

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

class utf8_locale
{
public:
	utf8_locale()
		: _previous(std::setlocale(LC_ALL, nullptr))
	{
		for (const char* name : { ".UTF-8", "C.UTF-8", "en_US.UTF-8" })
		{
			if (std::setlocale(LC_ALL, name) != nullptr)
			{
				_installed = true;
				break;
			}
		}
	}

	~utf8_locale()
	{
		std::setlocale(LC_ALL, _previous.c_str());
	}

	utf8_locale(const utf8_locale&) = delete;
	utf8_locale(utf8_locale&&) = delete;
	utf8_locale& operator=(const utf8_locale&) = delete;
	utf8_locale& operator=(utf8_locale&&) = delete;

	[[nodiscard]] ::testing::AssertionResult installed() const
	{
		if (_installed)
			return ::testing::AssertionSuccess();

		return ::testing::AssertionFailure() << "no UTF-8 locale could be set";
	}

private:
	std::string _previous;
	bool _installed = false;
};

int function_calls = 0;

int count_function_call()
{
	return ++function_calls;
}

template <class _Arg>
concept loggable = requires(narrow_trace& trace, _Arg&& argument) { trace.debug().log("{}", std::forward<_Arg>(argument)); };

struct threshold_case
{
	tracing::level configured = tracing::level::verbose;
	tracing::level line = tracing::level::verbose;
	bool written = false;
};

struct syslog_case
{
	tracing::level line = tracing::level::verbose;
	int severity = 0;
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

TEST_P(test_trace_threshold, LineIsWrittenOnlyAtConfiguredLevelOrAbove)
{
	narrow_trace trace;
	trace.set_level(GetParam().configured);

	trace.at(GetParam().line).log("line");

	ASSERT_EQ(trace.size(), GetParam().written ? size_t{ 1 } : size_t{ 0 });
}

INSTANTIATE_TEST_SUITE_P(Levels, test_trace_threshold,
	::testing::Values(
		threshold_case{ tracing::level::info, tracing::level::debug, false },
		threshold_case{ tracing::level::info, tracing::level::info, true },
		threshold_case{ tracing::level::info, tracing::level::notice, true },
		threshold_case{ tracing::level::verbose, tracing::level::verbose, true },
		threshold_case{ tracing::level::debug, tracing::level::verbose, false },
		threshold_case{ tracing::level::alert, tracing::level::critical, false },
		threshold_case{ tracing::level::emergency, tracing::level::alert, false },
		threshold_case{ tracing::level::emergency, tracing::level::emergency, true },
		threshold_case{ tracing::level::info, static_cast<tracing::level>(60), true },
		threshold_case{ tracing::level::notice, static_cast<tracing::level>(60), false },
		threshold_case{ static_cast<tracing::level>(60), tracing::level::info, false },
		threshold_case{ static_cast<tracing::level>(60), tracing::level::notice, true }));

TEST_P(test_trace_syslog, LevelMapsToSyslogSeverity)
{
	ASSERT_EQ(tracing::to_syslog_severity(GetParam().line), GetParam().severity);
}

INSTANTIATE_TEST_SUITE_P(Levels, test_trace_syslog,
	::testing::Values(
		syslog_case{ tracing::level::verbose, 7 },
		syslog_case{ tracing::level::debug, 7 },
		syslog_case{ tracing::level::info, 6 },
		syslog_case{ tracing::level::notice, 5 },
		syslog_case{ tracing::level::warning, 4 },
		syslog_case{ tracing::level::error, 3 },
		syslog_case{ tracing::level::critical, 2 },
		syslog_case{ tracing::level::alert, 1 },
		syslog_case{ tracing::level::emergency, 0 },
		syslog_case{ static_cast<tracing::level>(24), 7 },
		syslog_case{ static_cast<tracing::level>(60), 6 },
		syslog_case{ static_cast<tracing::level>(199), 1 },
		syslog_case{ static_cast<tracing::level>(255), 0 }));

TEST_F(test_trace, NewTraceWritesVerboseLines)
{
	narrow_trace trace;

	trace.verbose().log("first");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::verbose });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, DisabledTraceWritesNoLevel)
{
	narrow_trace trace;
	trace.disable();

	trace.emergency().log("dropped");

	ASSERT_EQ(trace.current_level(), std::nullopt);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, SetLevelAfterDisableWritesAgain)
{
	narrow_trace trace;
	trace.disable();
	trace.set_level(tracing::level::warning);

	trace.warning().log("written");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::warning });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, DisabledLineSkipsLazyArgument)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int calls = 0;

	trace.debug().log("{}", [&]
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

	trace.debug().log("calls {}", [&]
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

	trace.debug().log("{}", action);
	trace.info().log("{}", action);

	ASSERT_EQ(calls, 1);
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, FormatterRunsOnlyForWrittenLine)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int formats = 0;
	const counted_value value{ &formats };

	trace.debug().log("{}", value);
	trace.info().log("{}", value);

	ASSERT_EQ(formats, 1);
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, CallableWithFormatterIsPrintedNotCalled)
{
	narrow_trace trace;
	int calls = 0;

	trace.info().log("{}", printable_callable{ &calls });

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

	trace.debug().log("{}", &count_function_call);
	trace.info().log("{}", &count_function_call);

	auto written = trace.get_next_trace();
	ASSERT_EQ(function_calls, 1);
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "1");
}

TEST_F(test_trace, EmptyLineSkipsGuardedBlock)
{
	narrow_trace trace;
	trace.set_level(tracing::level::info);
	int block_runs = 0;

	if (auto line = trace.debug())
	{
		++block_runs;
		line.log("{}", block_runs);
	}

	ASSERT_EQ(block_runs, 0);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, LineKeepsLevelDecisionMadeWhenItWasCreated)
{
	narrow_trace trace;
	const auto line = trace.info();
	trace.disable();

	line.log("written");

	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, LazyArgumentsRunLeftToRight)
{
	narrow_trace trace;
	std::vector<int> order;

	trace.info().log("{} {} {}", [&]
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

	ASSERT_NO_THROW(trace.info().log("{}", []() -> int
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

	trace.info().log("{} {}", []() -> int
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

	trace.info().log(L"{} {} {}", user, "literal", returns_string{});

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), L"alice literal lazy");
}

TEST_F(test_trace, WideTraceKeepsNarrowTextThatCannotBeConverted)
{
	const utf8_locale locale;
	ASSERT_TRUE(locale.installed());
	wide_trace trace;
	const std::string invalid_utf8 = "V\xEDt";

	trace.info().log(L"{}", invalid_utf8);

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), L"V?t");
}

TEST_F(test_trace, EventCarriesLevelThreadTimeAndCallSite)
{
	narrow_trace trace;
	const auto before = std::chrono::system_clock::now();

	const auto call_line = std::source_location::current().line() + 1;
	trace.notice().log("located");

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

TEST_F(test_trace, LogAcceptsLazyTemporaryThatIsNotTriviallyCopyable)
{
	ASSERT_TRUE(loggable<returns_stored_text>);
	ASSERT_TRUE(loggable<utility::lazy_action<returns_stored_text>>);
}

TEST_F(test_trace, TraceLineCannotBeCopiedOrMoved)
{
	ASSERT_FALSE(std::is_copy_constructible_v<tracing::trace_line<std::string>>);
	ASSERT_FALSE(std::is_move_constructible_v<tracing::trace_line<std::string>>);
}

TEST_F(test_trace, ConsumerReceivesLinesFromSeveralProducers)
{
	narrow_trace trace;
	std::vector<std::thread> producers;
	for (int producer = 0; producer < producer_count; ++producer)
		producers.emplace_back([&trace, producer]
			{
				for (int line = 0; line < lines_per_producer; ++line)
					trace.info().log("{} {}", producer, line);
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
