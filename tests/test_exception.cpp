#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/exception/exception.h"

#include <exception>
#include <gtest/gtest.h>
#include <source_location>
#include <sstream>
#include <string>
#include <thread>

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
		throw exception::exception(L"Ano: {}, Ne: {}.", std::make_tuple(true, false));
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::exception(std::source_location::current(), std::this_thread::get_id(), L"Ano: {}, Ne: {}.", true, false);
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}
#else
	try
	{
		throw exception::exception(L"Ano: true, Ne: false.");
	}
	catch (const exception::exception& thrown)
	{
		const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Ano: true, Ne: false.");
		ASSERT_STREQ(thrown.what(), expected.c_str());
	}

	try
	{
		throw exception::exception(L"Ano: true, Ne: false.", std::source_location::current(), std::this_thread::get_id());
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

TEST_F(test_exception, TextWithoutArgumentsKeepsBraces)
{
	const exception::exception thrown("Device {3F2504E0-4F89} failed, payload {\"a\":1}");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed, payload {\"a\":1}");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, WideTextWithoutArgumentsKeepsBraces)
{
	const exception::exception thrown(L"Device {3F2504E0-4F89} failed");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "Device {3F2504E0-4F89} failed");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, WideTextIsStoredAsUtf8)
{
	const exception::exception thrown(L"P\u0159\u00edli\u0161 dlouh\u00e1 cesta");

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1 dlouh\xC3\xA1 cesta");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
TEST_F(test_exception, WideFormattedTextIsStoredAsUtf8)
{
	const exception::exception thrown(L"P\u0159\u00edli\u0161: {}", std::make_tuple(42));

	const auto expected = format_location(thrown.source_location(), thrown.thread_id(), "P\xC5\x99\xC3\xADli\xC5\xA1: 42");
	ASSERT_STREQ(thrown.what(), expected.c_str());
}

TEST_F(test_exception, InvalidFormatKeepsText)
{
	const exception::exception thrown("Value {} of {", std::make_tuple(42));

	ASSERT_NE(thrown.error().find("Value {} of {"), std::string::npos);
}
#endif
} // namespace framework_tests
