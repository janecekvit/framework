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
	utility::property<std::string, utility::public_access, thermostat> pin{ "0000" };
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

	[[nodiscard]] bool unlocks_with(const std::string& attempt) const
	{
		const std::string& stored = pin;
		return attempt == stored;
	}

private:
	void _store_target(int value)
	{
		_target = std::clamp(value, 5, 30);
		adjustments = adjustments + 1;
	}

	int _target = 20;
};

static_assert(!std::is_assignable_v<decltype(thermostat::adjustments)&, int>);
static_assert(!std::is_convertible_v<const decltype(thermostat::pin)&, const std::string&>);
static_assert(!std::is_convertible_v<decltype(thermostat::target)&, int&>);

void read_and_write_a_stored_value(thermostat& room)
{
	room.name = "bedroom";
	std::string& name = room.name;
	name += " upstairs";
	std::cout << "property<std::string>: '" << std::as_const(room).name->c_str() << "' has " << room.name->size() << " characters\n";
}

void write_through_a_setter(thermostat& room)
{
	room.target = 45;
	const int target = room.target;
	std::cout << "accessor_property<int>: asked for 45, the setter stored " << target << '\n';
}

void read_a_computed_value(thermostat& room)
{
	const double fahrenheit = room.target_fahrenheit;
	room.target_fahrenheit = 50.0;
	const int colder = room.target;
	std::cout << "accessor_property<double>: " << fahrenheit << " F before, 50 F written gives " << colder << " C\n";
}

void read_a_value_only_the_owner_writes(const thermostat& room)
{
	const int adjustments = room.adjustments;
	std::cout << "property<int, thermostat>: readable by anyone, written by the owner " << adjustments << " times\n";
}

void write_a_value_only_the_owner_reads(thermostat& room)
{
	room.pin = "4321";
	std::cout << "property<std::string, public_access, thermostat>: written by anyone, 0000 unlocks: " << room.unlocks_with("0000") << ", 4321 unlocks: " << room.unlocks_with("4321") << '\n';
}
} // namespace

void examples::run_property()
{
	std::cout << std::boolalpha;

	thermostat room;
	read_and_write_a_stored_value(room);
	write_through_a_setter(room);
	read_a_computed_value(room);
	read_a_value_only_the_owner_writes(room);
	write_a_value_only_the_owner_reads(room);
}
