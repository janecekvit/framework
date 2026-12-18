#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/exception/exception.h"

#include <cstdint>
#include <exception>
#include <gtest/gtest.h>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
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

TEST_F(test_exception, throw_exception_with_narrow_format_throws_exception)
{
	std::type_index thrown_type = typeid(void);

	try
	{
		exception::throw_exception("Ano: true, Ne: false.");
	}
	catch (const std::exception& thrown)
	{
		thrown_type = typeid(thrown);
	}

	ASSERT_EQ(thrown_type, std::type_index(typeid(exception::exception)));
}

TEST_F(test_exception, throw_exception_reports_place_of_call)
{
	std::uint_least32_t expected_line = 0;
	std::uint_least32_t thrown_line = 0;

	try
	{
		expected_line = std::source_location::current().line() + 1;
		exception::throw_exception("text");
	}
	catch (const exception::exception& thrown)
	{
		thrown_line = thrown.source_location().line();
	}

	ASSERT_EQ(thrown_line, expected_line);
}

TEST_F(test_exception, throw_exception_with_given_type_throws_that_type)
{
	ASSERT_THROW((exception::throw_exception<custom_error, const char*>("text")), custom_error);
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

TEST_F(test_exception, format_held_in_string_is_filled_with_arguments)
{
	const std::string format = "Port {} is taken";
	const exception::exception thrown(format, 8080);

	ASSERT_TRUE(thrown.error().ends_with(". Port 8080 is taken"));
}

TEST_F(test_exception, tuple_as_only_argument_is_rejected)
{
	const bool exception_takes_tuple = std::is_constructible_v<exception::exception, const char*, std::tuple<int>>;
	const bool wide_exception_takes_tuple = std::is_constructible_v<exception::wide_exception, const wchar_t*, std::tuple<int>>;

	ASSERT_FALSE(exception_takes_tuple);
	ASSERT_FALSE(wide_exception_takes_tuple);
}

TEST_F(test_exception, argument_without_formatter_is_rejected)
{
	const bool takes_formattable = std::is_constructible_v<exception::exception, const char*, int>;
	const bool takes_unformattable = std::is_constructible_v<exception::exception, const char*, unformattable>;

	ASSERT_TRUE(takes_formattable);
	ASSERT_FALSE(takes_unformattable);
}

TEST_F(test_exception, throw_exception_fills_format_with_arguments)
{
	std::string text;

	try
	{
		exception::throw_exception("Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		text = thrown.what();
	}

	ASSERT_TRUE(text.ends_with(". Ano: true, Ne: false."));
}

TEST_F(test_exception, throw_exception_fills_wide_format_with_arguments)
{
	std::wstring text;

	try
	{
		exception::throw_exception(L"Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::wide_exception& thrown)
	{
		text = thrown.wide_error();
	}

	ASSERT_TRUE(text.ends_with(L". Ano: true, Ne: false."));
}

TEST_F(test_exception, exception_reports_format_failure_in_what)
{
	const exception::exception thrown("{} of {}", 1);

	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, wide_exception_reports_format_failure_in_both_texts)
{
	const exception::wide_exception thrown(L"{} of {}", 1);

	ASSERT_NE(thrown.wide_error().find(L"Unexpected exception: "), std::wstring::npos);
	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, format_failure_keeps_format_text)
{
	const exception::exception thrown("Value {} of {", 42);

	ASSERT_NE(thrown.error().find("Value {} of {"), std::string::npos);
}

TEST_F(test_exception, wide_format_failure_keeps_format_text)
{
	const exception::wide_exception thrown(L"Value {} of {", 42);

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

TEST_F(test_exception, throw_exception_with_wide_format_throws_wide_exception)
{
	ASSERT_THROW(exception::throw_exception(L"Ano: true, Ne: false."), exception::wide_exception);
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
} // namespace
} // namespace framework_tests
