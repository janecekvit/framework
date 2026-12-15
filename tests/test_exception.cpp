#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/exception/exception.h"

#include <exception>
#include <gtest/gtest.h>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

using namespace janecekvit;

namespace framework_tests
{
namespace
{
std::string_view file_name_without_directory(const std::source_location& location)
{
	const std::string_view path = location.file_name();
	return path.substr(path.find_last_of("/\\") + 1);
}

std::string format_location(const std::source_location& location, const std::thread::id& thread, const std::string& suffix)
{
	const auto file_name = file_name_without_directory(location);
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
	const std::string_view after_file_name = whole.substr(std::string_view("File: ").size() + file_name_without_directory(thrown.source_location()).size());
	return std::wstring(after_file_name.begin(), after_file_name.end());
}
} // namespace

class test_exception : public ::testing::Test
{
};

TEST_F(test_exception, TestSimpleTextException)
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		throw exception::exception("Ano: {}, Ne: {}.", std::make_tuple(true, false));
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::exception(std::source_location::current(), std::this_thread::get_id(), "Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#else
	try
	{
		throw exception::exception("Ano: true, Ne: false.");
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::exception("Ano: true, Ne: false.", std::source_location::current(), std::this_thread::get_id());
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#endif

	try
	{
		throw exception::exception();
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		exception::throw_exception("Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#else
	try
	{
		exception::throw_exception("Ano: true, Ne: false.");
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#endif

	ASSERT_THROW(throw exception::exception(), std::exception);

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	ASSERT_THROW((exception::throw_exception("Ano: {}, Ne: {}.", true, false)), std::exception);
#else
	ASSERT_THROW(exception::throw_exception("Ano: true, Ne: false."), std::exception);
#endif
}

TEST_F(test_exception, TestWideTextException)
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		throw exception::wide_exception(L"Ano: {}, Ne: {}.", std::make_tuple(true, false));
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::wide_exception(std::source_location::current(), std::this_thread::get_id(), L"Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#else
	try
	{
		throw exception::wide_exception(L"Ano: true, Ne: false.");
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::wide_exception(L"Ano: true, Ne: false.", std::source_location::current(), std::this_thread::get_id());
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#endif

	try
	{
		throw exception::exception();
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		exception::throw_exception(L"Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#else
	try
	{
		exception::throw_exception(L"Ano: true, Ne: false.");
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#endif

	ASSERT_THROW(throw exception::exception(), std::exception);

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	ASSERT_THROW((exception::throw_exception(L"Ano: {}, Ne: {}.", true, false)), std::exception);
#else
	ASSERT_THROW(exception::throw_exception(L"Ano: true, Ne: false."), std::exception);
#endif
}

TEST_F(test_exception, WideErrorHasLocationAndThreadOfWhatBeforeText)
{
	const exception::wide_exception thrown(L"Ano: true, Ne: false.");

	ASSERT_TRUE(thrown.wide_error().starts_with(L"File: "));
	ASSERT_TRUE(thrown.wide_error().ends_with(wide_text_after_file_name(thrown)));
}

TEST_F(test_exception, WideErrorKeepsTextLocaleCannotConvert)
{
	const exception::wide_exception thrown(L"p\u0159\u010dloha \u4e2d.txt");

	ASSERT_TRUE(thrown.wide_error().ends_with(L"p\u0159\u010dloha \u4e2d.txt"));
}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
TEST_F(test_exception, ExceptionReportsFormatFailureInWhat)
{
	const exception::exception thrown("{} of {}", std::make_tuple(1));

	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, WideExceptionReportsFormatFailureInBothTexts)
{
	const exception::wide_exception thrown(L"{} of {}", std::make_tuple(1));

	ASSERT_NE(thrown.wide_error().find(L"Unexpected exception: "), std::wstring::npos);
	ASSERT_NE(std::string_view(thrown.what()).find("Unexpected exception: "), std::string_view::npos);
}

TEST_F(test_exception, FormatFailureKeepsFormatText)
{
	const exception::exception thrown("Value {} of {", std::make_tuple(42));

	ASSERT_NE(thrown.error().find("Value {} of {"), std::string::npos);
}

TEST_F(test_exception, WideFormatFailureKeepsFormatText)
{
	const exception::wide_exception thrown(L"Value {} of {", std::make_tuple(42));

	ASSERT_NE(thrown.wide_error().find(L"Value {} of {"), std::wstring::npos);
}

TEST_F(test_exception, WideFormattedTextIsUtf8InWhat)
{
	const exception::wide_exception thrown(L"P\u0159\u00edli\u0161: {}", std::make_tuple(42));

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1: 42");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}
#endif

TEST_F(test_exception, TextWithoutArgumentsKeepsBraces)
{
	const exception::exception thrown("Device {3F2504E0-4F89} failed, payload {\"a\":1}");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed, payload {\"a\":1}");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, WideTextWithoutArgumentsKeepsBraces)
{
	const exception::wide_exception thrown(L"Device {3F2504E0-4F89} failed");

	ASSERT_TRUE(thrown.wide_error().ends_with(L"Device {3F2504E0-4F89} failed"));
	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, WideTextIsUtf8InWhat)
{
	const exception::wide_exception thrown(L"P\u0159\u00edli\u0161 dlouh\u00e1 cesta \u4e2d");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1 dlouh\xC3\xA1 cesta \xE4\xB8\xAD");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, WhatNamesSourceFileWithoutDirectory)
{
	const exception::exception thrown("Ano");

	ASSERT_TRUE(std::string_view(thrown.what()).starts_with("File: test_exception.cpp("));
}

TEST_F(test_exception, ThrowExceptionWithWideFormatThrowsWideException)
{
	ASSERT_THROW(exception::throw_exception(L"Ano: true, Ne: false."), exception::wide_exception);
}

TEST_F(test_exception, ExceptionTakesNarrowFormatOnly)
{
	const bool takes_narrow_format = std::is_constructible_v<exception::exception, const char*>;
	const bool takes_wide_format = std::is_constructible_v<exception::exception, const wchar_t*>;

	ASSERT_TRUE(takes_narrow_format);
	ASSERT_FALSE(takes_wide_format);
}

TEST_F(test_exception, WideExceptionTakesWideFormatOnly)
{
	const bool takes_wide_format = std::is_constructible_v<exception::wide_exception, const wchar_t*>;
	const bool takes_narrow_format = std::is_constructible_v<exception::wide_exception, const char*>;

	ASSERT_TRUE(takes_wide_format);
	ASSERT_FALSE(takes_narrow_format);
}
} // namespace framework_tests
