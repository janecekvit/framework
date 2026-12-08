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
} // namespace framework_tests
