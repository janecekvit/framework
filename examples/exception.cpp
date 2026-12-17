#include "janecekvit/exception/exception.h"

#include "examples.h"

#include <iostream>
#include <string>
#include <tuple>

using namespace janecekvit;

namespace
{
void throw_with_the_helper()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		exception::throw_exception("Cannot open {}, error {}", "settings.json", 2);
#else
		exception::throw_exception("Cannot open the settings");
#endif
	}
	catch (const exception::exception& error)
	{
		std::cout << "throw_exception: " << error.what() << '\n';
		std::cout << "throw_exception: thrown at line " << error.source_location().line() << '\n';
	}
}

void throw_wide_text_with_the_helper()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		exception::throw_exception(L"Missing translation of {}", std::wstring(L"title"));
#else
		exception::throw_exception(L"Missing translation");
#endif
	}
	catch (const exception::wide_exception& error)
	{
		std::cout << "throw_exception with a wide format: what() as UTF-8: " << error.what() << '\n';
		std::cout << "throw_exception with a wide format: wide_error() has " << error.wide_error().size() << " characters\n";
	}
}

void throw_the_exception_itself()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		throw exception::exception("Value {} is above {}", std::make_tuple(42, 10));
#else
		throw exception::exception("Value is above the limit");
#endif
	}
	catch (const exception::exception& error)
	{
		std::cout << "exception: its constructor takes the arguments as a tuple: " << error.what() << '\n';
	}
}
} // namespace

void examples::run_exception()
{
	throw_with_the_helper();
	throw_wide_text_with_the_helper();
	throw_the_exception_itself();
}
