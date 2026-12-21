#include <gtest/gtest.h>
#include "janecekvit/compatibility/compiler_support.h"

#if defined(JANECEKVIT_TEST_INCLUDE_WITHOUT_STD_FORMAT)
#undef JANECEKVIT_HAS_STD_FORMAT
#include "janecekvit/tracing/trace.h"
#endif

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include "janecekvit/extensions/extension_method.h"
#include "janecekvit/synchronization/lock_owner.h"
#include "janecekvit/tracing/trace.h"
#include "janecekvit/utility/finally.h"
#include "janecekvit/utility/lazy.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <future>
#include <latch>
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

class recording_trace : public narrow_trace
{
public:
	using narrow_trace::narrow_trace;

	std::vector<std::string> processed;

protected:
	void _process(event&& new_event) override
	{
		processed.emplace_back(std::move(new_event).data());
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
namespace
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

TEST_P(test_trace_threshold, line_is_written_only_at_configured_level_or_more_important_one)
{
	narrow_trace trace;
	trace.set_level(GetParam().configured);

	trace.log(GetParam().line, "line");

	ASSERT_EQ(trace.size(), GetParam().written ? size_t{ 1 } : size_t{ 0 });
}

INSTANTIATE_TEST_SUITE_P(levels, test_trace_threshold,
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

TEST_P(test_trace_syslog, level_maps_to_syslog_severity)
{
	ASSERT_EQ(tracing::to_syslog_severity(GetParam().line), GetParam().severity);
}

INSTANTIATE_TEST_SUITE_P(levels, test_trace_syslog,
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

TEST_F(test_trace, new_trace_writes_debug_lines)
{
	narrow_trace trace;

	trace.log(tracing::level::debug, "first");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::debug });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, queue_of_trace_reports_no_lock_event)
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

TEST_F(test_trace, new_trace_writes_no_level_beyond_debug)
{
	narrow_trace trace;

	trace.log(custom_verbose, "dropped");

	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, disabled_trace_writes_no_level)
{
	narrow_trace trace;
	trace.disable();

	trace.log(tracing::level::emergency, "dropped");

	ASSERT_EQ(trace.current_level(), std::nullopt);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, set_level_after_disable_writes_again)
{
	narrow_trace trace;
	trace.disable();
	trace.set_level(tracing::level::warning);

	trace.log(tracing::level::warning, "written");

	ASSERT_EQ(trace.current_level(), std::optional{ tracing::level::warning });
	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, disabled_line_skips_lazy_argument)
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

TEST_F(test_trace, written_line_calls_lazy_argument_once)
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

TEST_F(test_trace, lazy_action_runs_only_for_written_line)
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

TEST_F(test_trace, formatter_runs_only_for_written_line)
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

TEST_F(test_trace, callable_with_formatter_is_printed_not_called)
{
	narrow_trace trace;
	int calls = 0;

	trace.log(tracing::level::info, "{}", printable_callable{ &calls });

	auto written = trace.get_next_trace();
	ASSERT_EQ(calls, 0);
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "printed");
}

TEST_F(test_trace, function_pointer_is_called_only_for_written_line)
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

TEST_F(test_trace, disabled_scope_skips_guarded_block)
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

TEST_F(test_trace, disabled_scope_calls_no_lazy_argument)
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

TEST_F(test_trace, scope_keeps_level_decision_made_when_it_was_started)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::info);
	trace.disable();

	scope.log("written");

	ASSERT_EQ(trace.size(), size_t{ 1 });
}

TEST_F(test_trace, scope_writes_each_line_as_its_own_event)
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

TEST_F(test_trace, scope_reports_level_it_was_started_at)
{
	narrow_trace trace;

	const auto scope = trace.scope(tracing::level::notice);

	ASSERT_EQ(scope.line_level(), tracing::level::notice);
}

TEST_F(test_trace, scope_event_carries_level_of_its_scope)
{
	narrow_trace trace;
	const auto scope = trace.scope(tracing::level::notice);

	scope.log("line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->line_level(), tracing::level::notice);
}

TEST_F(test_trace, scope_event_carries_time_from_scope_start_to_log_call)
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
	ASSERT_TRUE(written->duration().has_value());
	ASSERT_GE(written->duration()->count(), (before_log - after_start).count());
	ASSERT_LE(written->duration()->count(), (after_log - before_start).count());
}

TEST_F(test_trace, every_line_of_scope_is_measured_from_its_start)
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
	ASSERT_TRUE(second->duration().has_value());
	ASSERT_GE(second->duration()->count(), (before_second - after_start).count());
}

TEST_F(test_trace, line_written_by_log_has_no_duration)
{
	narrow_trace trace;

	trace.log(tracing::level::info, "line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_FALSE(written->duration().has_value());
}

#ifndef __APPLE__
TEST_F(test_trace, scope_event_carries_call_site_of_its_own_line)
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

TEST_F(test_trace, scope_is_subject_of_extension_method)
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

TEST_F(test_trace, lazy_arguments_run_left_to_right)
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

TEST_F(test_trace, exception_from_lazy_argument_becomes_line_text)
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

TEST_F(test_trace, line_of_failed_argument_names_argument_types)
{
	narrow_trace trace;
	int formats = 0;
	const counted_value value{ &formats };

	trace.log(tracing::level::info, "{} {}", []() -> int
		{
			throw std::runtime_error("lazy failure");
		},
		value);

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	const auto types_position = written->data().find("Type arguments: ");
	ASSERT_NE(types_position, std::string::npos);
	ASSERT_NE(written->data().find("counted_value", types_position), std::string::npos);
}

TEST_F(test_trace, wide_line_of_failed_argument_names_argument_types)
{
	wide_trace trace;

	trace.log(tracing::level::info, L"{} {}", []() -> int
		{
			throw std::runtime_error("lazy failure");
		},
		returns_wide_string{});

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	const auto types_position = written->data().find(L"Type arguments: ");
	ASSERT_NE(types_position, std::wstring::npos);
	ASSERT_NE(written->data().find(L"returns_wide_string", types_position), std::wstring::npos);
}

TEST_F(test_trace, lazy_arguments_after_throwing_one_are_skipped)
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

TEST_F(test_trace, trace_without_text_type_is_wide)
{
	const bool trace_is_wide = std::is_same_v<tracing::trace<>, wide_trace>;
	const bool scope_is_wide = std::is_same_v<tracing::trace_scope<>, tracing::trace_scope<std::wstring>>;

	ASSERT_TRUE(trace_is_wide);
	ASSERT_TRUE(scope_is_wide);
}

TEST_F(test_trace, wide_trace_formats_wide_text_and_lazy_result)
{
	wide_trace trace;
	const std::wstring user = L"alice";

	trace.log(tracing::level::info, L"{} {} {}", user, L"literal", returns_wide_string{});

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), L"alice literal lazy");
}

TEST_F(test_trace, wide_trace_rejects_narrow_text)
{
	ASSERT_FALSE(wide_loggable<std::string&>);
	ASSERT_FALSE(wide_loggable<std::string_view>);
	ASSERT_FALSE(wide_loggable<const char (&)[5]>);
	ASSERT_FALSE(wide_loggable<returns_string>);
}

TEST_F(test_trace, narrow_trace_rejects_wide_text)
{
	ASSERT_FALSE(loggable<std::wstring&>);
	ASSERT_FALSE(loggable<const wchar_t(&)[5]>);
	ASSERT_FALSE(loggable<returns_wide_string>);
}

TEST_F(test_trace, wide_trace_writes_text_of_exception_from_lazy_argument)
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

TEST_F(test_trace, event_carries_level_thread_time_and_call_site)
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

TEST_F(test_trace, event_data_of_temporary_is_returned_by_value)
{
	ASSERT_FALSE(std::is_reference_v<decltype(std::declval<narrow_trace::event>().data())>);
}

TEST_F(test_trace, log_accepts_cheap_and_lazy_arguments)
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

TEST_F(test_trace, log_rejects_unformattable_and_costly_arguments)
{
	ASSERT_FALSE(loggable<no_formatter&>);
	ASSERT_FALSE(loggable<returns_no_formatter>);
	ASSERT_FALSE(loggable<returns_nothing>);
	ASSERT_FALSE(loggable<const counts_calls&>);
	ASSERT_FALSE(loggable<std::string>);
}

TEST_F(test_trace, log_checks_placeholder_count_at_compile_time)
{
	const bool accepts_matching_count = accepts_text<trace_log_format<int, int>, two_placeholders>;
	const bool accepts_missing_argument = accepts_text<trace_log_format<int>, two_placeholders>;

	ASSERT_TRUE(accepts_matching_count);
	ASSERT_FALSE(accepts_missing_argument);
}

TEST_F(test_trace, log_checks_format_specification_against_lazy_result)
{
	const bool accepts_number_as_decimal = accepts_text<trace_log_format<returns_int>, decimal_placeholder>;
	const bool accepts_text_as_decimal = accepts_text<trace_log_format<returns_string>, decimal_placeholder>;

	ASSERT_TRUE(accepts_number_as_decimal);
	ASSERT_FALSE(accepts_text_as_decimal);
}

TEST_F(test_trace, scope_log_checks_format_at_compile_time)
{
	const bool accepts_matching_count = accepts_text<scope_log_format<int, int>, two_placeholders>;
	const bool accepts_missing_argument = accepts_text<scope_log_format<int>, two_placeholders>;
	const bool accepts_text_as_decimal = accepts_text<scope_log_format<returns_string>, decimal_placeholder>;

	ASSERT_TRUE(accepts_matching_count);
	ASSERT_FALSE(accepts_missing_argument);
	ASSERT_FALSE(accepts_text_as_decimal);
}

TEST_F(test_trace, log_accepts_lazy_temporary_that_is_not_trivially_copyable)
{
	ASSERT_TRUE(loggable<returns_stored_text>);
	ASSERT_TRUE(loggable<utility::lazy_action<returns_stored_text>>);
}

TEST_F(test_trace, scope_log_accepts_cheap_and_lazy_arguments)
{
	ASSERT_TRUE(scope_loggable<int>);
	ASSERT_TRUE(scope_loggable<std::string&>);
	ASSERT_TRUE(scope_loggable<returns_string>);
}

TEST_F(test_trace, scope_log_rejects_unformattable_and_costly_arguments)
{
	ASSERT_FALSE(scope_loggable<no_formatter&>);
	ASSERT_FALSE(scope_loggable<returns_nothing>);
	ASSERT_FALSE(scope_loggable<std::string>);
}

TEST_F(test_trace, sink_gets_event_on_writing_thread)
{
	std::thread::id sink_thread;
	std::string text;
	narrow_trace trace([&sink_thread, &text](narrow_trace::event&& written)
		{
			sink_thread = std::this_thread::get_id();
			text = std::move(written).data();
		});

	trace.log(tracing::level::info, "line {}", 1);

	ASSERT_EQ(sink_thread, std::this_thread::get_id());
	ASSERT_EQ(text, "line 1");
}

TEST_F(test_trace, event_given_to_sink_stays_out_of_queue)
{
	narrow_trace trace([](narrow_trace::event&&)
		{
		});

	trace.log(tracing::level::info, "line");

	ASSERT_EQ(trace.size(), 0u);
}

TEST_F(test_trace, sink_set_later_gets_next_event)
{
	int received = 0;
	narrow_trace trace;
	trace.log(tracing::level::info, "queued");

	trace.set_sink([&received](narrow_trace::event&&)
		{
			++received;
		});
	trace.log(tracing::level::info, "given to sink");

	ASSERT_EQ(received, 1);
	ASSERT_EQ(trace.size(), 1u);
}

TEST_F(test_trace, empty_sink_returns_events_to_queue)
{
	int received = 0;
	narrow_trace trace([&received](narrow_trace::event&&)
		{
			++received;
		});

	trace.set_sink({});
	trace.log(tracing::level::info, "queued");

	ASSERT_EQ(received, 0);
	ASSERT_EQ(trace.size(), 1u);
}

TEST_F(test_trace, exception_of_sink_leaves_log)
{
	narrow_trace trace([](narrow_trace::event&&)
		{
			throw std::runtime_error("sink failed");
		});

	ASSERT_THROW(trace.log(tracing::level::info, "line"), std::runtime_error);
}

TEST_F(test_trace, derived_trace_that_overrides_process_gets_event_instead_of_sink)
{
	int received = 0;
	recording_trace trace([&received](narrow_trace::event&&)
		{
			++received;
		});

	trace.log(tracing::level::info, "line");

	ASSERT_EQ(trace.processed, std::vector<std::string>{ "line" });
	ASSERT_EQ(received, 0);
}

TEST_F(test_trace, set_sink_waits_for_running_sink)
{
	std::promise<void> sink_entered;
	std::promise<void> release_sink;
	narrow_trace trace([&sink_entered, released = release_sink.get_future().share()](narrow_trace::event&&)
		{
			sink_entered.set_value();
			released.wait();
		});
	auto writer = std::async(std::launch::async, [&trace]
		{
			trace.log(tracing::level::info, "line");
		});
	const auto entered = sink_entered.get_future().wait_for(10s);

	auto replacing = std::async(std::launch::async, [&trace]
		{
			trace.set_sink({});
		});
	const auto before_release = replacing.wait_for(100ms);
	release_sink.set_value();

	ASSERT_EQ(entered, std::future_status::ready);
	ASSERT_EQ(before_release, std::future_status::timeout);
	ASSERT_EQ(replacing.wait_for(10s), std::future_status::ready);
}

TEST_F(test_trace, no_event_is_lost_while_sink_is_set_and_removed)
{
	std::atomic<int> given_to_sink = 0;
	narrow_trace trace;
	std::latch start(1);
	std::vector<std::thread> producers;
	for (int producer = 0; producer < producer_count; ++producer)
		producers.emplace_back([&trace, &start, producer]
			{
				start.wait();
				for (int line = 0; line < lines_per_producer; ++line)
					trace.log(tracing::level::info, "{} {}", producer, line);
			});

	start.count_down();
	for (int round = 0; round < lines_per_producer; ++round)
	{
		trace.set_sink([&given_to_sink](narrow_trace::event&&)
			{
				++given_to_sink;
			});
		trace.set_sink({});
	}

	for (auto& producer : producers)
		producer.join();

	ASSERT_EQ(given_to_sink + static_cast<int>(trace.size()), producer_count * lines_per_producer);
}

TEST_F(test_trace, level_source_decides_level_that_passes_threshold)
{
	narrow_trace trace;

	trace.set_level_source([](tracing::level line_level)
		{
			return line_level <= tracing::level::warning;
		});

	ASSERT_TRUE(trace.enabled(tracing::level::error));
	ASSERT_FALSE(trace.enabled(tracing::level::info));
}

TEST_F(test_trace, level_source_is_not_asked_for_level_below_threshold)
{
	int asked = 0;
	narrow_trace trace;
	trace.set_level(tracing::level::warning);
	trace.set_level_source([&asked](tracing::level)
		{
			++asked;
			return true;
		});

	trace.log(tracing::level::info, "line");

	ASSERT_EQ(asked, 0);
	ASSERT_EQ(trace.size(), 0u);
}

TEST_F(test_trace, line_dropped_by_level_source_is_not_formatted)
{
	int calls = 0;
	narrow_trace trace;
	trace.set_level_source([](tracing::level)
		{
			return false;
		});

	trace.log(tracing::level::error, "{}", [&calls]
		{
			return ++calls;
		});

	ASSERT_EQ(calls, 0);
	ASSERT_EQ(trace.size(), 0u);
}

TEST_F(test_trace, empty_level_source_leaves_threshold_alone_to_decide)
{
	narrow_trace trace;
	trace.set_level_source([](tracing::level)
		{
			return false;
		});

	trace.set_level_source({});

	ASSERT_TRUE(trace.enabled(tracing::level::info));
}

TEST_F(test_trace, event_carries_tag_of_its_trace)
{
	narrow_trace trace(std::uint32_t{ 7 });

	trace.log(tracing::level::info, "line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->tag(), 7u);
}

TEST_F(test_trace, one_sink_tells_traces_apart_by_tag)
{
	std::vector<std::uint32_t> tags;
	const auto collect = [&tags](narrow_trace::event&& written)
	{
		tags.emplace_back(written.tag());
	};
	narrow_trace first(collect, 1);
	narrow_trace second(collect, 2);

	second.log(tracing::level::info, "line");
	first.log(tracing::level::info, "line");

	ASSERT_EQ(tags, (std::vector<std::uint32_t>{ 2, 1 }));
}

TEST_F(test_trace, log_through_null_pointer_calls_no_lazy_argument)
{
	int calls = 0;
	narrow_trace* const target = nullptr;

	tracing::log(target, tracing::level::error, "{}", [&calls]
		{
			return ++calls;
		});

	ASSERT_EQ(calls, 0);
}

TEST_F(test_trace, log_through_pointer_writes_line)
{
	narrow_trace trace;
	const int value = 5;

	tracing::log(&trace, tracing::level::info, "value {} and {}", value, 7);

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->data(), "value 5 and 7");
	ASSERT_EQ(written->line_level(), tracing::level::info);
}

TEST_F(test_trace, log_through_pointer_to_derived_trace_reaches_its_process)
{
	recording_trace trace;

	tracing::log(&trace, tracing::level::info, "line");

	ASSERT_EQ(trace.processed, std::vector<std::string>{ "line" });
}

#ifndef __APPLE__
TEST_F(test_trace, log_through_pointer_carries_call_site_of_caller)
{
	narrow_trace trace;

	const auto expected_line = std::source_location::current().line() + 1;
	tracing::log(&trace, tracing::level::info, "line");

	auto written = trace.get_next_trace();
	ASSERT_TRUE(written.has_value());
	ASSERT_EQ(written->source_location().line(), expected_line);
	ASSERT_EQ(std::string_view(written->source_location().file_name()), std::string_view(std::source_location::current().file_name()));
}
#endif

TEST_F(test_trace, consumer_receives_lines_from_several_producers)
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

TEST_F(test_trace, full_queue_drops_oldest_event)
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

TEST_F(test_trace, queue_without_room_drops_every_event)
{
	narrow_trace trace;
	trace.set_queue_limit(0);

	trace.log(tracing::level::info, "first");

	ASSERT_EQ(trace.dropped_events(), 1u);
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, lowered_queue_limit_drops_oldest_events_on_next_write)
{
	narrow_trace trace;
	trace.log(tracing::level::info, "first");
	trace.log(tracing::level::info, "second");
	trace.log(tracing::level::info, "third");
	trace.set_queue_limit(1);

	trace.log(tracing::level::info, "fourth");

	const auto kept = trace.get_next_trace();
	ASSERT_EQ(trace.dropped_events(), 3u);
	ASSERT_TRUE(kept.has_value());
	ASSERT_EQ(kept->data(), "fourth");
	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, flush_drops_queued_events)
{
	narrow_trace trace;
	trace.log(tracing::level::info, "first");
	trace.log(tracing::level::info, "second");

	trace.flush();

	ASSERT_EQ(trace.size(), size_t{ 0 });
}

TEST_F(test_trace, empty_queue_gives_no_event)
{
	narrow_trace trace;

	ASSERT_FALSE(trace.get_next_trace().has_value());
}

TEST_F(test_trace, wait_returns_queued_event)
{
	narrow_trace trace;
	trace.log(tracing::level::info, "queued");

	const auto event = trace.get_next_trace_wait();

	ASSERT_EQ(event.data(), "queued");
}

TEST_F(test_trace, wait_blocks_until_line_is_written)
{
	narrow_trace trace;
	auto waiting = std::async(std::launch::async, [&trace]
		{
			return trace.get_next_trace_wait();
		});
	const auto status_before_line = waiting.wait_for(50ms);

	trace.log(tracing::level::info, "written");

	ASSERT_EQ(status_before_line, std::future_status::timeout);
	ASSERT_EQ(waiting.wait_for(10s), std::future_status::ready);
	ASSERT_EQ(waiting.get().data(), "written");
}

TEST_F(test_trace, timed_wait_gives_no_event_when_no_line_is_written_in_time)
{
	narrow_trace trace;

	ASSERT_FALSE(trace.get_next_trace_wait_for(0ms).has_value());
}

TEST_F(test_trace, timed_wait_is_ended_by_line_written_during_wait)
{
	narrow_trace trace;
	std::promise<void> consumer_started;
	auto consumer_started_future = consumer_started.get_future();
	auto waiting = std::async(std::launch::async, [&trace, &consumer_started]
		{
			consumer_started.set_value();
			return trace.get_next_trace_wait_for(60s);
		});
	consumer_started_future.wait();

	trace.log(tracing::level::info, "written");

	ASSERT_EQ(waiting.wait_for(10s), std::future_status::ready);
	const auto event = waiting.get();
	ASSERT_TRUE(event.has_value());
	ASSERT_EQ(event->data(), "written");
}

#if defined(JANECEKVIT_HAS_JTHREAD)
TEST_F(test_trace, requested_stop_ends_wait_for_next_trace)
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

TEST_F(test_trace, wait_with_stop_token_returns_queued_event)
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

} // namespace
} // namespace framework_tests

#endif
