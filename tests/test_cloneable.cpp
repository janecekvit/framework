#include "janecekvit/memory/cloneable.h"

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <utility>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct shape : memory::cloneable<shape>
{
	explicit shape(std::string shape_name)
		: name(std::move(shape_name))
	{
	}

	std::string name;
};

struct polygon : memory::cloneable_as<polygon, shape>
{
	polygon(std::string shape_name, int corner_count)
		: cloneable_as(std::move(shape_name))
		, corners(corner_count)
	{
	}

	int corners = 0;
	std::shared_ptr<int> token = std::make_shared<int>(0);
};

struct square : memory::cloneable_as<square, polygon>
{
	explicit square(int side_length)
		: cloneable_as("square", 4)
		, side(side_length)
	{
	}

	int side = 0;
};

class test_cloneable : public ::testing::Test
{
};

TEST_F(test_cloneable, clone_through_base_gives_another_object_of_derived_class)
{
	const polygon original("triangle", 3);
	const shape& base = original;

	const std::unique_ptr<shape> copy = base.clone();

	ASSERT_NE(dynamic_cast<const polygon*>(copy.get()), nullptr);
	ASSERT_NE(copy.get(), &base);
}

TEST_F(test_cloneable, clone_copies_state_of_base_and_derived_class)
{
	const polygon original("triangle", 3);
	const shape& base = original;

	const std::unique_ptr<shape> copy = base.clone();

	const auto* copied = dynamic_cast<const polygon*>(copy.get());
	ASSERT_NE(copied, nullptr);
	ASSERT_EQ(copied->name, "triangle");
	ASSERT_EQ(copied->corners, 3);
}

TEST_F(test_cloneable, clone_of_class_derived_twice_is_most_derived_class)
{
	const square original(5);
	const shape& base = original;

	const std::unique_ptr<shape> copy = base.clone();

	const auto* copied = dynamic_cast<const square*>(copy.get());
	ASSERT_NE(copied, nullptr);
	ASSERT_EQ(copied->side, 5);
}

TEST_F(test_cloneable, deleting_through_interface_destroys_derived_object)
{
	auto owned = std::make_unique<polygon>("triangle", 3);
	const std::weak_ptr<int> token = owned->token;
	std::unique_ptr<memory::cloneable<shape>> interface = std::move(owned);

	interface.reset();

	ASSERT_TRUE(token.expired());
}

} // namespace
} // namespace framework_tests
