#include "janecekvit/utility/property.h"

#include "examples.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

using namespace janecekvit;

namespace
{
class thermostat
{
public:
	utility::property<std::string> name{ "living room" };
	utility::property<int, thermostat> adjustments{ 0 };
	utility::accessor_property<int> target{
		[this]
		{
			return _target;
		},
		[this](const int& value)
		{
			_store_target(value);
		}
	};
	utility::accessor_property<double> target_fahrenheit{
		[this]
		{
			return _target * 9.0 / 5.0 + 32.0;
		},
		[this](const double& value)
		{
			_store_target(static_cast<int>((value - 32.0) * 5.0 / 9.0));
		}
	};

private:
	void _store_target(int value)
	{
		_target = std::clamp(value, 5, 30);
		adjustments = adjustments + 1;
	}

	int _target = 20;
};

static_assert(!std::is_assignable_v<decltype(thermostat::adjustments)&, int>);
static_assert(!std::is_convertible_v<decltype(thermostat::target)&, int&>);
} // namespace

void examples::run_property()
{
	thermostat room;
	room.name = "bedroom";
	room.target = 45;

	const std::string& name = room.name;
	const int target = room.target;
	const double fahrenheit = room.target_fahrenheit;
	std::cout << name << " asked for 45 and got " << target << " C, which is " << fahrenheit << " F\n";

	room.target_fahrenheit = 50.0;
	const int colder = room.target;
	const int adjustments = std::as_const(room).adjustments;
	std::cout << "50 F is " << colder << " C, set by " << adjustments << " adjustments\n";
}
