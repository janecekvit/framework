#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/exception.h"

#include <gtest/gtest.h>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

using namespace janecekvit;

namespace framework_tests
{
namespace
{
std::string format_location(const std::source_location& location, const std::thread::id& thread, const std::string& suffix)
{
	const auto file_name = location.file_name();
	const auto function_name = location.function_name();
	const auto line = location.line();
	const auto column = location.column();

#ifdef __cpp_lib_formatters
	const std::string thread_text = std::format("{}", thread);
#else
	std::ostringstream thread_stream;
	thread_stream << thread;
	const std::string thread_text = thread_stream.str();
#endif

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	return std::format("File: {}({}:{}) '{}'. Thread: {}. {}", file_name, line, column, function_name, thread_text, suffix);
#else
	std::ostringstream stream;
	stream << "File: " << file_name << "(" << line << ":" << column << ") '" << function_name << "'. Thread: " << thread_text << ". " << suffix;
	return stream.str();
#endif
}

std::wstring wide_text_after_file_name(const exception::exception& thrown)
{
	const std::string_view whole = thrown.what();
	const std::string_view after_file_name = whole.substr(std::string_view("File: ").size() + std::string_view(thrown.source_location().file_name()).size());
	return std::wstring(after_file_name.begin(), after_file_name.end());
}

struct custom_error : exception::exception
{
	using janecekvit::exception::exception::exception;
};

struct unformattable
{
};

#if defined(JANECEKVIT_HAS_STD_FORMAT)
struct error_with_own_constructor : exception::exception
{
	template <class... _Args>
	explicit error_with_own_constructor(janecekvit::exception::located_format<char> format, _Args&&... arguments)
		: exception::exception(std::move(format), std::forward<_Args>(arguments)...)
	{
	}
};

struct error_with_forwarded_format : exception::exception
{
	template <class _Fmt, class... _Args>
	error_with_forwarded_format(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: exception::exception(std::move(location), std::move(thread), std::forward<_Fmt>(format), std::forward<_Args>(arguments)...)
	{
	}
};

struct error_with_checked_format : exception::exception
{
	template <class... _Args>
	explicit error_with_checked_format(janecekvit::exception::located_format<char, std::type_identity_t<_Args>...> format, _Args&&... arguments)
		: exception::exception(std::move(format), std::forward<_Args>(arguments)...)
	{
	}
};

#if defined(JANECEKVIT_TEST_LITERAL_FORMAT_IS_CHECKED)
void throw_with_format_that_misses_argument()
{
	throw exception::exception("{} of {}", 1);
}
#endif
#elif defined(JANECEKVIT_TEST_LITERAL_FORMAT_IS_CHECKED)
#error "an exception checks no format without std::format"
#endif

std::source_location other_place()
{
	return std::source_location::current();
}

class test_exception : public ::testing::Test
{
};

TEST_F(test_exception, default_exception_has_location_and_thread_only)
{
	const exception::exception thrown;

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, location_and_thread_default_to_place_of_construction)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const exception::exception thrown("text");

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_EQ(thrown.thread_id(), std::this_thread::get_id());
}

TEST_F(test_exception, wide_exception_reports_place_of_its_construction)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const exception::wide_exception thrown(L"text");

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_EQ(thrown.thread_id(), std::this_thread::get_id());
}

TEST_F(test_exception, given_location_and_thread_replace_place_of_construction)
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	const exception::exception thrown(other_place(), std::thread::id(), "Ano: {}, Ne: {}.", true, false);
#else
	const exception::exception thrown("Ano: true, Ne: false.", other_place(), std::thread::id());
#endif

	const auto expected = format_location(other_place(), std::thread::id(), "Ano: true, Ne: false.");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, wide_exception_takes_given_location_and_thread)
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	const exception::wide_exception thrown(other_place(), std::thread::id(), L"Ano: {}, Ne: {}.", true, false);
#else
	const exception::wide_exception thrown(L"Ano: true, Ne: false.", other_place(), std::thread::id());
#endif

	const auto expected = format_location(other_place(), std::thread::id(), "Ano: true, Ne: false.");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, exception_with_inherited_constructors_reports_place_of_its_construction)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const custom_error thrown("text");

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_EQ(thrown.thread_id(), std::this_thread::get_id());
}

TEST_F(test_exception, wide_error_has_location_and_thread_of_what_before_text)
{
	const exception::wide_exception thrown(L"Ano: true, Ne: false.");

	ASSERT_TRUE(thrown.wide_error().starts_with(L"File: "));
	ASSERT_TRUE(thrown.wide_error().ends_with(wide_text_after_file_name(thrown)));
}

TEST_F(test_exception, wide_error_keeps_text_locale_cannot_convert)
{
	const exception::wide_exception thrown(L"p\u0159\u010dloha \u4e2d.txt");

	ASSERT_TRUE(thrown.wide_error().ends_with(L"p\u0159\u010dloha \u4e2d.txt"));
}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
TEST_F(test_exception, arguments_fill_format)
{
	const exception::exception thrown("Ano: {}, Ne: {}.", true, false);

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, exception_with_arguments_reports_place_of_its_construction)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const exception::exception thrown("Ano: {}.", true);

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_EQ(thrown.thread_id(), std::this_thread::get_id());
}

TEST_F(test_exception, wide_exception_with_arguments_reports_place_of_its_construction)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const exception::wide_exception thrown(L"Ano: {}.", true);

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_EQ(thrown.thread_id(), std::this_thread::get_id());
}

TEST_F(test_exception, format_passed_on_by_derived_exception_keeps_place_of_its_caller)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const error_with_own_constructor thrown("Ano: {}.", true);

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_TRUE(thrown.error().ends_with(". Ano: true."));
}

TEST_F(test_exception, checked_format_passed_on_by_derived_exception_keeps_place_of_its_caller)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const error_with_checked_format thrown("Ano: {}.", true);

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_TRUE(thrown.error().ends_with(". Ano: true."));
}

TEST_F(test_exception, text_without_arguments_passed_on_by_derived_exception_keeps_place_of_its_caller)
{
	const auto expected_line = std::source_location::current().line() + 1;
	const error_with_own_constructor thrown("Device {3F2504E0-4F89} failed");

	ASSERT_EQ(thrown.source_location().line(), expected_line);
	ASSERT_TRUE(thrown.error().ends_with(". Device {3F2504E0-4F89} failed"));
}

TEST_F(test_exception, format_forwarded_with_given_location_is_checked_at_run_time)
{
	const error_with_forwarded_format thrown(other_place(), std::thread::id(), "{} of {}", 1);

	ASSERT_NE(thrown.error().find("Unexpected exception: "), std::string::npos);
}

TEST_F(test_exception, format_held_in_string_is_filled_with_arguments)
{
	const std::string format = "Port {} is taken";
	const exception::exception thrown(format, 8080);

	ASSERT_TRUE(thrown.error().ends_with(". Port 8080 is taken"));
}

TEST_F(test_exception, tuple_argument_is_accepted_exactly_where_it_has_formatter)
{
	const bool tuple_has_formatter = constraints::has_formatter<std::tuple<int>, char>;
	const bool tuple_has_wide_formatter = constraints::has_formatter<std::tuple<int>, wchar_t>;
	const bool exception_takes_tuple = std::is_constructible_v<exception::exception, const char*, std::tuple<int>>;
	const bool wide_exception_takes_tuple = std::is_constructible_v<exception::wide_exception, const wchar_t*, std::tuple<int>>;

	ASSERT_EQ(exception_takes_tuple, tuple_has_formatter);
	ASSERT_EQ(wide_exception_takes_tuple, tuple_has_wide_formatter);
}

TEST_F(test_exception, argument_without_formatter_is_rejected)
{
	const bool takes_formattable = std::is_constructible_v<exception::exception, const char*, int>;
	const bool takes_unformattable = std::is_constructible_v<exception::exception, const char*, unformattable>;

	ASSERT_TRUE(takes_formattable);
	ASSERT_FALSE(takes_unformattable);
}

TEST_F(test_exception, arguments_fill_wide_format)
{
	const exception::wide_exception thrown(L"Ano: {}, Ne: {}.", true, false);

	ASSERT_TRUE(thrown.wide_error().ends_with(L". Ano: true, Ne: false."));
}

TEST_F(test_exception, exception_reports_failure_of_format_held_in_string_in_what)
{
	const std::string format = "{} of {}";
	const exception::exception thrown(format, 1);

	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, wide_exception_reports_failure_of_format_held_in_string_in_both_texts)
{
	const std::wstring format = L"{} of {}";
	const exception::wide_exception thrown(format, 1);

	ASSERT_NE(thrown.wide_error().find(L"Unexpected exception: "), std::wstring::npos);
	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, format_failure_keeps_format_text)
{
	const std::string format = "Value {} of {";
	const exception::exception thrown(format, 42);

	ASSERT_NE(thrown.error().find("Value {} of {"), std::string::npos);
}

TEST_F(test_exception, wide_format_failure_keeps_format_text)
{
	const std::wstring format = L"Value {} of {";
	const exception::wide_exception thrown(format, 42);

	ASSERT_NE(thrown.wide_error().find(L"Value {} of {"), std::wstring::npos);
}

TEST_F(test_exception, wide_formatted_text_is_utf8_in_what)
{
	const exception::wide_exception thrown(L"P\u0159\u00edli\u0161: {}", 42);

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1: 42");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}
#endif

TEST_F(test_exception, text_without_arguments_keeps_braces)
{
	const exception::exception thrown("Device {3F2504E0-4F89} failed, payload {\"a\":1}");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed, payload {\"a\":1}");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, wide_text_without_arguments_keeps_braces)
{
	const exception::wide_exception thrown(L"Device {3F2504E0-4F89} failed");

	ASSERT_TRUE(thrown.wide_error().ends_with(L"Device {3F2504E0-4F89} failed"));
	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, wide_text_is_utf8_in_what)
{
	const exception::wide_exception thrown(L"P\u0159\u00edli\u0161 dlouh\u00e1 cesta \u4e2d");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1 dlouh\xC3\xA1 cesta \xE4\xB8\xAD");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, copy_and_move_of_exception_cannot_throw)
{
	static_assert(std::is_nothrow_copy_constructible_v<exception::exception>);
	static_assert(std::is_nothrow_move_constructible_v<exception::exception>);
	static_assert(std::is_nothrow_copy_assignable_v<exception::exception>);
	static_assert(std::is_nothrow_move_assignable_v<exception::exception>);
	static_assert(std::is_nothrow_copy_constructible_v<exception::wide_exception>);
	static_assert(std::is_nothrow_move_constructible_v<exception::wide_exception>);
	static_assert(std::is_nothrow_copy_assignable_v<exception::wide_exception>);
	static_assert(std::is_nothrow_move_assignable_v<exception::wide_exception>);
}

TEST_F(test_exception, moved_exception_keeps_its_text)
{
	exception::wide_exception source(L"failed");
	const std::string expected = source.error();
	const std::wstring expected_wide = source.wide_error();

	const auto target = std::move(source);

	ASSERT_EQ(target.error(), expected);
	ASSERT_EQ(target.wide_error(), expected_wide);
	ASSERT_EQ(source.error(), expected);
	ASSERT_EQ(source.wide_error(), expected_wide);
}

TEST_F(test_exception, move_assigned_exception_keeps_its_text)
{
	exception::wide_exception source(L"failed");
	exception::wide_exception target(L"other");
	const std::string expected = source.error();
	const std::wstring expected_wide = source.wide_error();

	target = std::move(source);

	ASSERT_EQ(target.error(), expected);
	ASSERT_EQ(target.wide_error(), expected_wide);
	ASSERT_EQ(source.error(), expected);
	ASSERT_EQ(source.wide_error(), expected_wide);
}

TEST_F(test_exception, exception_takes_narrow_format_only)
{
	const bool takes_narrow_format = std::is_constructible_v<exception::exception, const char*>;
	const bool takes_wide_format = std::is_constructible_v<exception::exception, const wchar_t*>;

	ASSERT_TRUE(takes_narrow_format);
	ASSERT_FALSE(takes_wide_format);
}

TEST_F(test_exception, wide_exception_takes_wide_format_only)
{
	const bool takes_wide_format = std::is_constructible_v<exception::wide_exception, const wchar_t*>;
	const bool takes_narrow_format = std::is_constructible_v<exception::wide_exception, const char*>;

	ASSERT_TRUE(takes_wide_format);
	ASSERT_FALSE(takes_narrow_format);
}

TEST_F(test_exception, place_and_thread_set_by_hand_may_be_variables)
{
	const auto location = std::source_location::current();
	const auto thread = std::this_thread::get_id();

	const exception::exception error(location, thread, "text");

	ASSERT_EQ(error.source_location().line(), location.line());
	ASSERT_EQ(error.thread_id(), thread);
}

} // namespace
} // namespace framework_tests
