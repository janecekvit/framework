#include "janecekvit/memory/not_null_ptr.h"

#include "examples.h"

#include <iostream>
#include <memory>
#include <string>

using namespace janecekvit;

namespace
{
void print_length(const memory::not_null_ptr<std::shared_ptr<std::string>>& text)
{
	std::cout << "'" << *text << "' has " << text->size() << " characters\n";
}
} // namespace

void examples::run_not_null_ptr()
{
	const memory::not_null_ptr<std::shared_ptr<std::string>> shared(std::make_shared<std::string>("shared text"));
	print_length(shared);

	const auto created = memory::make_not_null_ptr<std::shared_ptr<std::string>>("made in place");
	print_length(created);

	int stack_value = 7;
	const memory::not_null_ptr<int*> observer(&stack_value, memory::non_owning);
	const memory::not_null_ptr<int*> owner(new int(8), memory::owning);
	std::cout << "observed " << *observer << ", owned " << *owner << '\n';

	try
	{
		std::shared_ptr<std::string> missing;
		const memory::not_null_ptr<std::shared_ptr<std::string>> rejected(missing);
	}
	catch (const std::exception&)
	{
		std::cout << "an empty shared_ptr is rejected with an exception\n";
	}
}
