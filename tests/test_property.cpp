#include "janecekvit/utility/property.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct simple_value
{
	explicit simple_value(int count)
	{
		// reserve + push_back: vector(count) here trips a GCC 14 -Warray-bounds false positive in Release.
		values.reserve(static_cast<std::size_t>(count));
		for (int index = 0; index < count; ++index)
			values.push_back(index);
	}

	std::vector<int> values;
};

struct property_holder
{
	using value_property = utility::property<simple_value, property_holder, property_holder>;

	value_property value;

	property_holder()
		: value(0)
	{
	}

	explicit property_holder(const simple_value& source)
		: value(source)
	{
	}

	explicit property_holder(simple_value&& source)
		: value(std::move(source))
	{
	}

	explicit property_holder(const value_property& source)
		: value(source)
	{
	}

	explicit property_holder(value_property&& source)
		: value(std::move(source))
	{
	}

	property_holder& operator=(const simple_value& source)
	{
		value = source;
		return *this;
	}

	property_holder& operator=(simple_value&& source)
	{
		value = std::move(source);
		return *this;
	}

	simple_value* operator->()
	{
		return value.operator->();
	}

	const simple_value* operator->() const
	{
		return value.operator->();
	}

	bool holds(const simple_value& expected) const
	{
		return expected.values == value->values;
	}
};
} // namespace

class test_property : public ::testing::Test
{
};

TEST_F(test_property, TestPropertyConstruction)
{
	simple_value source(5);
	const simple_value const_source(10);
	simple_value moved_source(15);

	utility::property<simple_value> value(source);
	ASSERT_EQ(value->values.size(), std::size_t{ 5 });

	const utility::property<simple_value> const_value(const_source);
	ASSERT_EQ(const_value->values.size(), std::size_t{ 10 });

	utility::property<simple_value> moved_value(std::move(moved_source));
	ASSERT_EQ(moved_value->values.size(), std::size_t{ 15 });

	utility::property<simple_value> copied_property(value);
	ASSERT_EQ(copied_property->values.size(), std::size_t{ 5 });

	utility::property<simple_value> copied_const_property(const_value);
	ASSERT_EQ(copied_const_property->values.size(), std::size_t{ 10 });

	utility::property<simple_value> moved_property(std::move(moved_value));
	ASSERT_EQ(moved_property->values.size(), std::size_t{ 15 });
}

TEST_F(test_property, TestPropertyConstructionPrivate)
{
	simple_value source(5);
	const simple_value const_source(10);
	simple_value moved_source(15);

	property_holder value(source);
	ASSERT_TRUE(value.holds(simple_value(5)));

	property_holder const_value(const_source);
	ASSERT_TRUE(const_value.holds(simple_value(10)));

	property_holder moved_value(std::move(moved_source));
	ASSERT_TRUE(moved_value.holds(simple_value(15)));

	property_holder copied_holder(value);
	ASSERT_TRUE(copied_holder.holds(simple_value(5)));

	property_holder copied_const_holder(const_value);
	ASSERT_TRUE(copied_const_holder.holds(simple_value(10)));

	property_holder moved_holder(std::move(moved_value));
	ASSERT_TRUE(moved_holder.holds(simple_value(15)));
}

TEST_F(test_property, TestPropertyAssign)
{
	simple_value source(5);
	const simple_value const_source(10);
	simple_value moved_source(15);

	auto value = utility::property<simple_value>(source);
	const auto const_value = utility::property<simple_value>(const_source);
	auto moved_value = utility::property<simple_value>(std::move(moved_source));

	auto copied_value = value;
	ASSERT_EQ(copied_value->values.size(), std::size_t{ 5 });

	const auto copied_const_value = const_value;
	ASSERT_EQ(copied_const_value->values.size(), std::size_t{ 10 });

	auto moved_to_value = std::move(moved_value);
	ASSERT_EQ(moved_to_value->values.size(), std::size_t{ 15 });
	ASSERT_EQ(moved_value->values.size(), std::size_t{ 0 });
}

TEST_F(test_property, TestPropertyAssignPrivate)
{
	simple_value source(5);
	const simple_value const_source(10);
	simple_value moved_source(15);

	property_holder value;
	value = source;
	ASSERT_TRUE(value.holds(simple_value(5)));

	property_holder const_value;
	const_value = const_source;
	ASSERT_TRUE(const_value.holds(simple_value(10)));

	property_holder moved_value;
	moved_value = std::move(moved_source);
	ASSERT_TRUE(moved_value.holds(simple_value(15)));
}

TEST_F(test_property, TestPropertyUserDefinedConversions)
{
	auto true_value = utility::property<int>(5);
	ASSERT_TRUE(static_cast<bool>(true_value));
	const auto false_value = utility::property<int>(0);
	ASSERT_FALSE(static_cast<bool>(false_value));

	auto value = utility::property<int>(10);
	const int copied = value;
	const int& const_reference = value;
	int& reference = value;
	int moved = std::move(value);

	ASSERT_EQ(copied, 10);
	ASSERT_EQ(const_reference, 10);
	ASSERT_EQ(reference, 10);
	ASSERT_EQ(moved, 10);
}

TEST_F(test_property, TestPropertyContainersMethods)
{
	auto value = utility::property<std::vector<int>>(5);
	ASSERT_EQ(value.size(), std::size_t{ 5 });
	ASSERT_EQ(*value.begin(), 0);
	ASSERT_EQ(*std::prev(value.end()), 0);
}

TEST_F(test_property, TestPropertyArrowOperator)
{
	auto property = utility::property<std::vector<int>>(std::vector<int>(5));
	property->emplace_back(10);
	ASSERT_EQ(property->size(), std::size_t{ 6 });

	const auto const_property = property;
	ASSERT_EQ(const_property->at(5), 10);
}

TEST_F(test_property, TestPropertyArrowOperatorPrivate)
{
	simple_value source(5);
	property_holder holder(source);

	holder->values.emplace_back(10);
	ASSERT_EQ(holder->values.size(), std::size_t{ 6 });

	const auto const_holder = holder;
	ASSERT_EQ(const_holder->values.at(5), 10);
}

TEST_F(test_property, TestPropertyArrowOperatorOnPointer)
{
	std::vector<int> items(5);

	auto property = utility::property<std::vector<int>*>(&items);
	property->emplace_back(10);
	ASSERT_EQ(property->size(), std::size_t{ 6 });

	const auto const_property = property;
	ASSERT_EQ(const_property->at(5), 10);
}

TEST_F(test_property, TestPropertyArrowOperatorOnPointerPrivate)
{
	struct pointer_holder
	{
		explicit pointer_holder(std::vector<int>* items)
			: value(items)
		{
		}

		std::vector<int>* operator->()
		{
			return value.operator->();
		}

		const std::vector<int>* operator->() const
		{
			return value.operator->();
		}

		utility::property<std::vector<int>*, pointer_holder, pointer_holder> value;
	};

	std::vector<int> items(5);

	pointer_holder holder(&items);
	holder->emplace_back(10);
	ASSERT_EQ(holder->size(), std::size_t{ 6 });

	const auto const_holder = holder;
	ASSERT_EQ(const_holder->at(5), 10);
}

TEST_F(test_property, TestPropertyAddressMethods)
{
	auto shared_value = std::make_shared<int>(5);
	utility::property<std::shared_ptr<int>> property(shared_value);
	ASSERT_EQ(*&property, shared_value);

	const auto const_property = property;
	ASSERT_EQ(*&const_property, shared_value);
}

TEST_F(test_property, TestPropertyAddressMethodsPrivate)
{
	auto shared_value = std::make_shared<simple_value>(5);

	struct shared_holder
	{
		explicit shared_holder(const std::shared_ptr<simple_value>& source)
			: value(source)
		{
		}

		utility::property<std::shared_ptr<simple_value>, shared_holder, shared_holder> value;

		const std::shared_ptr<simple_value>* operator&() const
		{
			return &value;
		}
	};

	shared_holder holder(shared_value);
	ASSERT_EQ(*&holder, shared_value);

	const auto const_holder = holder;
	ASSERT_EQ(*&const_holder, shared_value);
}

TEST_F(test_property, TestPropertyWithLambda)
{
	struct lambda_holder
	{
		utility::property<int> value;

		lambda_holder()
			: value([&]() -> const int&
				  {
					  return hidden_value;
				  },
				  [&](int new_value)
				  {
					  hidden_value = new_value * new_value;
				  })
		{
		}

		int hidden_value = 10;
	};

	lambda_holder holder;

	ASSERT_EQ(static_cast<int>(holder.value), 10);
	ASSERT_EQ(holder.hidden_value, 10);

	holder.value = 10;
	ASSERT_EQ(static_cast<int>(holder.value), 100);
	ASSERT_EQ(holder.hidden_value, 100);
}

TEST_F(test_property, TestPropertyWithLambdaPrivate)
{
	struct lambda_holder
	{
		utility::property<int, lambda_holder, lambda_holder> value;

		lambda_holder()
			: value([&]() -> const int&
				  {
					  return hidden_value;
				  },
				  [&](int new_value)
				  {
					  hidden_value = new_value * new_value;
				  })
		{
		}

		int get_value() const
		{
			return value;
		}

		void set_value(int new_value)
		{
			value = new_value;
		}

		int hidden_value = 10;
	};

	lambda_holder holder;

	ASSERT_EQ(holder.get_value(), 10);
	ASSERT_EQ(holder.hidden_value, 10);

	holder.set_value(10);
	ASSERT_EQ(holder.get_value(), 100);
	ASSERT_EQ(holder.hidden_value, 100);
}

TEST_F(test_property, TestPropertyWithLambdaUserDefinedConversions)
{
	std::vector<int> hidden_items(10);
	utility::property<std::vector<int>> property([&]() -> const std::vector<int>&
		{
			return hidden_items;
		},
		[&](const std::vector<int>& new_items)
		{
			hidden_items = new_items;
			hidden_items.emplace_back(1);
		});

	ASSERT_EQ(property.size(), std::size_t{ 10 });
	ASSERT_EQ(hidden_items.size(), std::size_t{ 10 });

	std::vector<int>& items = property;
	items.emplace_back(1);

	ASSERT_EQ(property.size(), std::size_t{ 11 });
	ASSERT_EQ(hidden_items.size(), std::size_t{ 11 });

	std::vector<int> moved_items = std::move(property);
	ASSERT_EQ(moved_items.size(), std::size_t{ 11 });
	ASSERT_EQ(hidden_items.size(), std::size_t{ 0 });
}

TEST_F(test_property, TestPropertyCopyKeepsAccessors)
{
	int hidden_value = 1;
	utility::property<int> source([&]() -> const int&
		{
			return hidden_value;
		},
		[&](int new_value)
		{
			hidden_value = new_value;
		});

	auto copy = source;
	hidden_value = 42;
	ASSERT_EQ(42, static_cast<int>(copy));

	utility::property<int> assigned;
	assigned = source;
	hidden_value = 7;
	ASSERT_EQ(7, static_cast<int>(assigned));
}

TEST_F(test_property, TestPropertySetLvalueAndSetter)
{
	utility::property<int> value(1);
	int input = 5;
	value.set(input);
	ASSERT_EQ(5, static_cast<int>(value));

	int captured = 0;
	value.set(utility::property<int>::setter([&captured](const int& new_value)
		{
			captured = new_value;
		}));
	value = 9;
	ASSERT_EQ(9, captured);
}

TEST_F(test_property, CopyAssignmentFollowsSetterAccess)
{
	const bool assigns_with_public_setter = std::is_copy_assignable_v<utility::property<int>>;
	const bool assigns_with_private_setter = std::is_copy_assignable_v<utility::property<int, property_holder>>;

	ASSERT_TRUE(assigns_with_public_setter);
	ASSERT_FALSE(assigns_with_private_setter);
}

TEST_F(test_property, OwnerAssignsPropertyWithPrivateSetter)
{
	const property_holder source(simple_value(5));
	property_holder target;

	target = source;

	ASSERT_TRUE(target.holds(simple_value(5)));
}

TEST_F(test_property, ThrowFromGetterReachesCaller)
{
	const utility::property<int> value([]() -> const int&
		{
			throw std::runtime_error("getter");
		},
		[](const int&)
		{
		});

	ASSERT_THROW(static_cast<void>(static_cast<int>(value)), std::runtime_error);
	ASSERT_THROW(static_cast<void>(static_cast<bool>(value)), std::runtime_error);
	ASSERT_THROW(static_cast<void>(&value), std::runtime_error);
}

} // namespace framework_tests
