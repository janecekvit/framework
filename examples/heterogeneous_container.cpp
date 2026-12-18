#include "janecekvit/storage/heterogeneous_container.h"

#include "examples.h"

#include <functional>
#include <iostream>
#include <string>

using namespace janecekvit;

void examples::run_heterogeneous_container()
{
	storage::heterogeneous_container<> settings;
	settings.emplace(8080);
	settings.emplace(std::string("localhost"));
	settings.emplace(std::string("backup.local"));
	settings.emplace(2.5);
	settings.emplace(std::function<int(int)>([](int port)
		{
			return port + 1;
		}));

	const int port = settings.first<int>();
	std::cout << "port: " << port << '\n';

	for (const auto& host : settings.get<std::string>())
		std::cout << "host: " << host.get() << '\n';

	std::cout << "next port: " << settings.call_first<std::function<int(int)>>(port) << '\n';
	std::cout << "doubles: " << settings.size<double>() << ", floats: " << settings.size<float>() << '\n';

	try
	{
		static_cast<void>(settings.first<float>());
	}
	catch (const std::exception&)
	{
		std::cout << "asking for the first float throws, none is stored\n";
	}
}
