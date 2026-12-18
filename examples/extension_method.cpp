#include "janecekvit/extensions/extension_method.h"

#include "examples.h"

#include <algorithm>
#include <iostream>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

using namespace janecekvit;

namespace
{
struct person
{
	std::string name;
	int age = 0;
	std::string email;
};

constexpr extensions::extension_method trim{ [](std::string_view text) noexcept
	{
		const auto first = text.find_first_not_of(' ');
		if (first == std::string_view::npos)
			return std::string_view{};

		return text.substr(first, text.find_last_not_of(' ') - first + 1);
	} };

constexpr extensions::extension_method is_adult{ [](const person& value) noexcept
	{
		return value.age >= 18;
	} };

constexpr extensions::extension_method_with_arguments has_email_domain{ [](const person& value, std::string_view domain) noexcept
	{
		return value.email.ends_with(domain);
	} };
} // namespace

void examples::run_extension_method()
{
	const person alice{ "  Alice  ", 34, "alice@example.com" };
	const person bob{ "Bob", 16, "bob@mail.com" };
	const person carol{ "Carol", 41, "carol@mail.com" };
	const std::vector<person> people{ alice, bob, carol };

	static_assert(("  Bob  " | trim) == "Bob");
	std::cout << "trimmed name: '" << (alice.name | trim) << "'\n";

	const bool colleague = alice | (is_adult && has_email_domain("@example.com"));
	std::cout << "alice is an adult colleague: " << std::boolalpha << colleague << '\n';

	const auto is_external_adult = is_adult && !has_email_domain("@example.com");
	std::cout << "external adults: " << std::ranges::count_if(people, is_external_adult) << '\n';
	for (const person& external : people | std::views::filter(is_external_adult))
		std::cout << "  " << external.name << '\n';
}
