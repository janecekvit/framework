#include "janecekvit/exception/exception.h"

#include "examples.h"

#include <iostream>
#include <string>

using namespace janecekvit;

namespace
{
struct limit_error : exception::exception
{
	using janecekvit::exception::exception::exception;
};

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

void throw_own_exception_type()
{
	try
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		throw limit_error("Value {} is above {}", 42, 10);
#else
		throw limit_error("Value is above the limit");
#endif
	}
	catch (const exception::exception& error)
	{
		std::cout << "limit_error: inherits the constructors: " << error.what() << '\n';
		std::cout << "limit_error: thrown at line " << error.source_location().line() << '\n';
	}
}
} // namespace

void examples::run_exception()
{
	throw_with_arguments();
	throw_wide_text();
	throw_own_exception_type();
}
