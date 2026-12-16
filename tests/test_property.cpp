#include "janecekvit/utility/property.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
template <class _Resource>
const _Resource& value_of(const utility::property<_Resource>& source)
{
	return source;
}

template <class _Property, class _Value>
concept settable = requires(_Property property, _Value value) {
	property.set(value);
};

template <class _Property>
concept arrow_reachable = requires(_Property property) {
	property.operator->();
};

template <class _Property>
concept addressable = requires(_Property property) {
	&property;
};

struct backing_store
{
	int value = 0;
	int writes = 0;

	utility::property<int> make_property()
	{
		return utility::property<int>([this]() -> const int&
			{
				return value;
			},
			[this](const int& new_value)
			{
				value = new_value;
				++writes;
			});
	}
};

struct guarded_owner
{
	using guarded_property = utility::property<std::vector<int>, guarded_owner, guarded_owner>;

	guarded_property items;

	guarded_owner() = default;

	explicit guarded_owner(std::vector<int> source)
		: items(std::move(source))
	{
	}

	void assign(const std::vector<int>& source)
	{
		items = source;
	}

	void set(const std::vector<int>& source)
	{
		items.set(source);
	}

	void append(int item)
	{
		items->emplace_back(item);
	}

	const std::vector<int>& read() const
	{
		return items;
	}

	std::size_t size() const
	{
		return items.size();
	}

	std::size_t size_through_arrow() const
	{
		return items->size();
	}

	std::vector<int> iterate() const
	{
		return std::vector<int>(items.begin(), items.end());
	}

	const std::vector<int>* address() const
	{
		return &items;
	}
};

struct guarded_pointer_owner
{
	utility::property<std::vector<int>*, guarded_pointer_owner, guarded_pointer_owner> items;

	explicit guarded_pointer_owner(std::vector<int>* source)
		: items(source)
	{
	}

	void append(int item)
	{
		items->emplace_back(item);
	}

	std::size_t size() const
	{
		return items->size();
	}
};

struct guarded_accessor_owner
{
	int stored = 0;
	utility::property<int, guarded_accessor_owner, guarded_accessor_owner> value;

	guarded_accessor_owner()
		: value([this]() -> const int&
			  {
				  return stored;
			  },
			  [this](const int& new_value)
			  {
				  stored = new_value * 2;
			  })
	{
	}

	void assign(int new_value)
	{
		value = new_value;
	}

	int read() const
	{
		return value;
	}
};

class test_property : public ::testing::Test
{
};

TEST_F(test_property, default_property_holds_value_initialized_resource)
{
	const utility::property<int> value;

	ASSERT_EQ(value_of(value), 0);
}

TEST_F(test_property, property_built_from_lvalue_holds_its_copy)
{
	const std::vector<int> source{ 1, 2, 3 };

	const utility::property<std::vector<int>> value(source);

	ASSERT_EQ(value_of(value), source);
}

TEST_F(test_property, property_built_from_rvalue_takes_its_content)
{
	std::vector<int> source{ 1, 2, 3 };

	const utility::property<std::vector<int>> value(std::move(source));

	ASSERT_EQ(value_of(value), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(source.empty());
}

TEST_F(test_property, copy_of_property_holds_same_value)
{
	const utility::property<std::vector<int>> source(std::vector<int>{ 1, 2, 3 });

	const auto copy = source;

	ASSERT_EQ(value_of(copy), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, move_of_property_takes_its_value)
{
	utility::property<std::vector<int>> source(std::vector<int>{ 1, 2, 3 });

	const auto target = std::move(source);

	ASSERT_EQ(value_of(target), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(value_of(source).empty());
}

TEST_F(test_property, move_assignment_takes_value)
{
	utility::property<std::vector<int>> source(std::vector<int>{ 1, 2, 3 });
	utility::property<std::vector<int>> target;

	target = std::move(source);

	ASSERT_EQ(value_of(target), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(value_of(source).empty());
}

TEST_F(test_property, assignment_of_value_replaces_stored_value)
{
	utility::property<int> value(1);

	value = 5;

	ASSERT_EQ(value_of(value), 5);
}

TEST_F(test_property, assignment_accepts_value_convertible_to_resource)
{
	utility::property<std::string> text;

	text = "converted";

	ASSERT_EQ(value_of(text), "converted");
}

TEST_F(test_property, set_replaces_stored_value)
{
	utility::property<int> value(1);
	const int input = 5;

	value.set(input);

	ASSERT_EQ(value_of(value), 5);
}

TEST_F(test_property, read_goes_through_getter)
{
	backing_store store;
	const auto value = store.make_property();

	store.value = 7;

	ASSERT_EQ(value_of(value), 7);
}

TEST_F(test_property, assignment_of_value_goes_through_setter)
{
	backing_store store;
	auto value = store.make_property();

	value = 5;

	ASSERT_EQ(store.value, 5);
	ASSERT_EQ(store.writes, 1);
}

TEST_F(test_property, set_goes_through_setter)
{
	backing_store store;
	auto value = store.make_property();

	value.set(5);

	ASSERT_EQ(store.value, 5);
	ASSERT_EQ(store.writes, 1);
}

TEST_F(test_property, set_given_setter_installs_it)
{
	utility::property<int> value(1);
	int received = 0;

	value.set(utility::property<int>::setter([&received](const int& new_value)
		{
			received = new_value;
		}));
	value = 9;

	ASSERT_EQ(received, 9);
}

TEST_F(test_property, copy_of_property_keeps_accessors)
{
	backing_store store;
	const auto source = store.make_property();

	auto copy = source;
	copy = 42;

	ASSERT_EQ(store.value, 42);
	ASSERT_EQ(value_of(copy), 42);
}

TEST_F(test_property, moved_property_keeps_accessors)
{
	backing_store store;
	auto source = store.make_property();

	auto target = std::move(source);
	target = 42;

	ASSERT_EQ(store.value, 42);
	ASSERT_EQ(value_of(target), 42);
}

TEST_F(test_property, copy_assignment_takes_accessors)
{
	backing_store store;
	const auto source = store.make_property();
	utility::property<int> target;

	target = source;
	target = 42;

	ASSERT_EQ(store.value, 42);
	ASSERT_EQ(value_of(target), 42);
}

TEST_F(test_property, move_assignment_takes_accessors)
{
	backing_store store;
	auto source = store.make_property();
	utility::property<int> target;

	target = std::move(source);
	target = 42;

	ASSERT_EQ(store.value, 42);
	ASSERT_EQ(value_of(target), 42);
}

TEST_F(test_property, property_converts_to_bool_of_its_value)
{
	const utility::property<int> non_zero(5);
	const utility::property<int> zero(0);

	ASSERT_TRUE(static_cast<bool>(non_zero));
	ASSERT_FALSE(static_cast<bool>(zero));
}

TEST_F(test_property, mutable_reference_writes_into_stored_value)
{
	utility::property<int> value(5);

	int& reference = value;
	reference = 7;

	ASSERT_EQ(value_of(value), 7);
}

TEST_F(test_property, mutable_reference_writes_into_value_behind_getter)
{
	backing_store store;
	auto value = store.make_property();

	int& reference = value;
	reference = 7;

	ASSERT_EQ(store.value, 7);
}

TEST_F(test_property, rvalue_property_gives_its_value_away)
{
	utility::property<std::vector<int>> value(std::vector<int>{ 1, 2, 3 });

	const std::vector<int> taken = std::move(value);

	ASSERT_EQ(taken, (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(value_of(value).empty());
}

TEST_F(test_property, begin_and_end_span_stored_container)
{
	const utility::property<std::vector<int>> value(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(std::vector<int>(value.begin(), value.end()), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, size_is_size_of_stored_container)
{
	const utility::property<std::vector<int>> value(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(value.size(), std::size_t{ 3 });
}

TEST_F(test_property, arrow_reaches_member_of_stored_value)
{
	utility::property<std::vector<int>> value(std::vector<int>{ 1, 2, 3 });

	value->emplace_back(4);

	ASSERT_EQ(value_of(value), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_property, arrow_of_const_property_reaches_member_of_stored_value)
{
	const utility::property<std::vector<int>> value(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(value->size(), std::size_t{ 3 });
}

TEST_F(test_property, arrow_of_pointer_property_reaches_pointee)
{
	std::vector<int> items{ 1, 2, 3 };
	utility::property<std::vector<int>*> value(&items);

	value->emplace_back(4);

	ASSERT_EQ(items, (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_property, arrow_of_const_pointer_property_reaches_pointee)
{
	std::vector<int> items{ 1, 2, 3 };
	const utility::property<std::vector<int>*> value(&items);

	ASSERT_EQ(value->size(), std::size_t{ 3 });
}

TEST_F(test_property, address_of_property_is_address_of_stored_value)
{
	utility::property<int> value(5);

	int* const address = &value;

	ASSERT_EQ(address, std::addressof(value_of(value)));
}

TEST_F(test_property, address_of_const_property_is_address_of_stored_value)
{
	const utility::property<int> value(5);

	const int* const address = &value;

	ASSERT_EQ(address, std::addressof(value_of(value)));
}

TEST_F(test_property, throw_from_getter_reaches_caller)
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

TEST_F(test_property, private_setter_hides_writing_from_others)
{
	using guarded = utility::property<int, guarded_owner>;

	static_assert(settable<utility::property<int>, int>);
	static_assert(!settable<guarded, int>);
	static_assert(!std::is_assignable_v<guarded&, int>);
	static_assert(!std::is_constructible_v<guarded, int>);
	static_assert(!std::is_convertible_v<guarded&, int&>);
}

TEST_F(test_property, private_setter_leaves_reading_to_others)
{
	using guarded = utility::property<int, guarded_owner>;

	static_assert(std::is_convertible_v<const guarded&, const int&>);
}

TEST_F(test_property, private_getter_hides_reading_from_others)
{
	using hidden = utility::property<int, utility::public_access, guarded_owner>;

	static_assert(std::is_convertible_v<const utility::property<int>&, const int&>);
	static_assert(!std::is_convertible_v<const hidden&, const int&>);
	static_assert(!std::is_constructible_v<bool, const hidden&>);
}

TEST_F(test_property, private_getter_hides_mutable_access_from_others)
{
	using hidden = utility::property<int, utility::public_access, guarded_owner>;

	static_assert(std::is_convertible_v<utility::property<int>&, int&>);
	static_assert(arrow_reachable<utility::property<int>&>);
	static_assert(addressable<utility::property<int>&>);
	static_assert(!std::is_convertible_v<hidden&, int&>);
	static_assert(!std::is_convertible_v<hidden, int&&>);
	static_assert(!arrow_reachable<hidden&>);
	static_assert(!addressable<hidden&>);
}

TEST_F(test_property, private_getter_leaves_writing_to_others)
{
	using hidden = utility::property<int, utility::public_access, guarded_owner>;

	static_assert(std::is_assignable_v<hidden&, int>);
	static_assert(settable<hidden, int>);
}

TEST_F(test_property, copy_assignment_follows_setter_access)
{
	static_assert(std::is_copy_assignable_v<utility::property<int>>);
	static_assert(!std::is_copy_assignable_v<utility::property<int, guarded_owner>>);
}

TEST_F(test_property, owner_builds_property_with_private_setter)
{
	const guarded_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.read(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, owner_assigns_value_to_property_with_private_setter)
{
	guarded_owner owner;

	owner.assign(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.read(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, owner_sets_property_with_private_setter)
{
	guarded_owner owner;

	owner.set(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.read(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, owner_copies_property_with_private_setter)
{
	const guarded_owner source(std::vector<int>{ 1, 2, 3 });
	guarded_owner target;

	target = source;

	ASSERT_EQ(target.read(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_property, owner_reaches_member_through_arrow_of_private_property)
{
	guarded_owner owner(std::vector<int>{ 1, 2, 3 });

	owner.append(4);

	ASSERT_EQ(owner.read(), (std::vector<int>{ 1, 2, 3, 4 }));
	ASSERT_EQ(owner.size_through_arrow(), std::size_t{ 4 });
}

TEST_F(test_property, owner_reaches_pointee_through_arrow_of_private_pointer_property)
{
	std::vector<int> items{ 1, 2, 3 };
	guarded_pointer_owner owner(&items);

	owner.append(4);

	ASSERT_EQ(items, (std::vector<int>{ 1, 2, 3, 4 }));
	ASSERT_EQ(owner.size(), std::size_t{ 4 });
}

TEST_F(test_property, owner_iterates_private_container_property)
{
	const guarded_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.iterate(), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(owner.size(), std::size_t{ 3 });
}

TEST_F(test_property, owner_takes_address_of_private_property)
{
	const guarded_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.address(), std::addressof(owner.read()));
}

TEST_F(test_property, owner_reads_and_writes_private_property_through_accessors)
{
	guarded_accessor_owner owner;

	owner.assign(5);

	ASSERT_EQ(owner.stored, 10);
	ASSERT_EQ(owner.read(), 10);
}

} // namespace
} // namespace framework_tests
