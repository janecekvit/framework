#include "janecekvit/exception/exception.h"

#include "examples.h"

#include <iostream>
#include <string>
#include <tuple>

using namespace janecekvit;

namespace
{
void load_settings([[maybe_unused]] const std::string& path)
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	exception::throw_exception("Cannot open {}, error {}", path, 2);
#else
	exception::throw_exception("Cannot open the settings");
#endif
}

void load_translation()
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	throw exception::wide_exception(L"Missing translation of {}", std::make_tuple(std::wstring(L"title")));
#else
	throw exception::wide_exception(L"Missing translation");
#endif
}
} // namespace

void examples::run_exception()
{
	try
	{
		load_settings("settings.json");
	}
	catch (const exception::exception& error)
	{
		std::cout << "what: " << error.what() << '\n';
		std::cout << "thrown at line " << error.source_location().line() << '\n';
	}

	try
	{
		load_translation();
	}
	catch (const exception::wide_exception& error)
	{
		std::cout << "what as UTF-8: " << error.what() << '\n';
		std::cout << "wide text has " << error.wide_error().size() << " characters\n";
	}
}
