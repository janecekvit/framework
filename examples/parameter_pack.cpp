#include "janecekvit/storage/parameter_pack.h"

#include "examples.h"

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>

using namespace janecekvit;

void examples::run_parameter_pack()
{
	std::unordered_map<std::string, std::function<void(const storage::parameter_pack&)>> commands;
	commands.emplace("resize", [](const storage::parameter_pack& arguments)
		{
			const auto [width, height] = arguments.get_pack<int, int>();
			std::cout << "resize to " << width << " x " << height << '\n';
		});
	commands.emplace("rename", [](const storage::parameter_pack& arguments)
		{
			const auto [name] = arguments.get_pack<std::string>();
			std::cout << "rename to " << name << '\n';
		});

	commands.at("resize")(storage::parameter_pack(1920, 1080));
	commands.at("rename")(storage::parameter_pack(std::string("report")));

	try
	{
		commands.at("resize")(storage::parameter_pack(1920));
	}
	catch (const std::invalid_argument& error)
	{
		std::cout << "resize with one argument: " << error.what() << '\n';
	}
}
