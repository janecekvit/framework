#include "janecekvit/exception/exception.h"

#include "examples.h"

#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

using namespace janecekvit;

namespace
{
struct limit_error : exception::exception
{
	using janecekvit::exception::exception::exception;
};

#if defined(JANECEKVIT_HAS_STD_FORMAT)
struct port_error : exception::exception
{
	template <class... _Args>
	explicit port_error(int failed_port, janecekvit::exception::located_format<char, std::type_identity_t<_Args>...> format, _Args&&... arguments)
		: exception::exception(std::move(format), std::forward<_Args>(arguments)...)
		, port(failed_port)
	{
	}

	int port = 0;
};
#endif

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

void throw_exception_with_own_constructor()
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		throw port_error(8080, "Port {} is taken by {}", 8080, "another service");
	}
	catch (const port_error& error)
	{
		std::cout << "port_error: passes a checked located_format on: " << error.what() << '\n';
		std::cout << "port_error: thrown at line " << error.source_location().line() << " for port " << error.port << '\n';
	}
#else
	std::cout << "port_error: located_format needs std::format\n";
#endif
}

void throw_format_held_in_string()
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	try
	{
		const std::string format = "Cannot open {}, error {} of {}";
		throw exception::exception(format, "settings.json", 2);
	}
	catch (const exception::exception& error)
	{
		std::cout << "exception: a format held in a string is checked as the exception is built: " << error.what() << '\n';
	}
#else
	std::cout << "exception: a text is no format without std::format\n";
#endif
}
} // namespace

void examples::run_exception()
{
	throw_with_arguments();
	throw_wide_text();
	throw_own_exception_type();
	throw_exception_with_own_constructor();
	throw_format_held_in_string();
}
