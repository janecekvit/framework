#include "janecekvit/exception/exception.h"

#include "examples.h"

#include <iostream>
#include <string>

using namespace janecekvit;

namespace
{
void throw_with_arguments()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		throw exception::exception("Cannot open {}, error {}", "settings.json", 2);
#else
		throw exception::exception("Cannot open the settings");
#endif
	}
	catch (const exception::exception& error)
	{
		std::cout << "exception: " << error.what() << '\n';
		std::cout << "exception: thrown at line " << error.source_location().line() << '\n';
	}
}

void throw_wide_text()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		throw exception::wide_exception(L"Missing translation of {}", std::wstring(L"title"));
#else
		throw exception::wide_exception(L"Missing translation");
#endif
	}
	catch (const exception::wide_exception& error)
	{
		std::cout << "wide_exception: what() as UTF-8: " << error.what() << '\n';
		std::cout << "wide_exception: wide_error() has " << error.wide_error().size() << " characters\n";
	}
}

void throw_with_the_helper()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		exception::throw_exception("Value {} is above {}", 42, 10);
#else
		exception::throw_exception("Value is above the limit");
#endif
	}
	catch (const exception::exception& error)
	{
		std::cout << "throw_exception: throws by itself: " << error.what() << '\n';
	}
}
} // namespace

void examples::run_exception()
{
	throw_with_arguments();
	throw_wide_text();
	throw_with_the_helper();
}
