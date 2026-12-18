#include "janecekvit/storage/resource_wrapper.h"

#include "examples.h"

#include <iostream>
#include <stdexcept>
#include <string>

using namespace janecekvit;

namespace
{
int open_connection(const std::string& host)
{
	std::cout << "open connection to " << host << '\n';
	return 7;
}
} // namespace

void examples::run_resource_wrapper()
{
	{
		storage::resource_wrapper connection(open_connection("db.local"), [](int& handle)
			{
				std::cout << "close connection " << handle << '\n';
			});

		connection.update([](int& handle)
			{
				std::cout << "query on connection " << handle << '\n';
			});
	}

	{
		storage::resource_wrapper lost(
			open_connection("cache.local"),
			[](int&)
			{
				throw std::runtime_error("connection is already lost");
			},
			[](const std::exception& error)
			{
				std::cout << "close failed: " << error.what() << '\n';
			});
	}
}
