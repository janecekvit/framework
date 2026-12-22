#include "janecekvit/utility/property.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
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

template <class _Resource>
_Resource value_of(const utility::accessor_property<_Resource>& source)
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

	utility::accessor_property<int> make_property()
	{
		return utility::accessor_property<int>([this]()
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
	utility::accessor_property<int, guarded_accessor_owner, guarded_accessor_owner> value;

	guarded_accessor_owner()
		: value([this]()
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

	void set(int new_value)
	{
		value.set(new_value);
	}

	void assign_from(const guarded_accessor_owner& other)
	{
		value = other.value;
	}

	void move_assign_from(guarded_accessor_owner&& other)
	{
		value = std::move(other.value);
	}

	int read() const
	{
		return value;
	}

	bool is_set() const
	{
		return static_cast<bool>(value);
	}
};

struct guarded_text_owner
{
	std::string stored;
	utility::accessor_property<std::string, guarded_text_owner, guarded_text_owner> text;

	explicit guarded_text_owner(std::string initial_text)
		: stored(std::move(initial_text))
		, text([this]()
			  {
				  return stored;
			  },
			  [this](const std::string& new_text)
			  {
				  stored = new_text;
			  })
	{
	}

	std::size_t length() const
	{
		return text->size();
	}
};

struct guarded_pointer_accessor_owner
{
	std::string pointee;
	utility::accessor_property<std::string*, guarded_pointer_accessor_owner, guarded_pointer_accessor_owner> text;

	explicit guarded_pointer_accessor_owner(std::string initial_text)
		: pointee(std::move(initial_text))
		, text([this]()
			  {
				  return &pointee;
			  },
			  [](std::string* const&)
			  {
			  })
	{
	}

	std::size_t length() const
	{
		return text->size();
	}
};

struct throwing_move
{
	throwing_move() = default;
	throwing_move(const throwing_move&) = default;

	throwing_move(throwing_move&&) noexcept(false)
	{
	}

	throwing_move& operator=(const throwing_move&) = default;

	throwing_move& operator=(throwing_move&&) noexcept(false)
	{
		return *this;
	}

	~throwing_move() = default;
};

struct mutable_flag
{
	operator bool()
	{
		return true;
	}
};

struct without_default
{
	explicit without_default(int)
	{
	}
};

struct pinned
{
	pinned() = default;
	~pinned() = default;
	pinned(const pinned&) = delete;
	pinned(pinned&&) = delete;
	pinned& operator=(const pinned&) = delete;
	pinned& operator=(pinned&&) = delete;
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

TEST_F(test_property, move_of_property_may_throw_only_when_move_of_resource_may)
{
	static_assert(std::is_nothrow_move_constructible_v<utility::property<std::string>>);
	static_assert(std::is_nothrow_move_assignable_v<utility::property<std::string>>);
	static_assert(std::is_nothrow_move_constructible_v<guarded_owner>);
	static_assert(std::is_nothrow_move_assignable_v<guarded_owner>);
	static_assert(!std::is_nothrow_move_constructible_v<utility::property<throwing_move>>);
	static_assert(!std::is_nothrow_move_assignable_v<utility::property<throwing_move>>);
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

TEST_F(test_property, getter_may_compute_its_value)
{
	int width = 3;
	int height = 4;
	const utility::accessor_property<int> area([&width, &height]()
		{
			return width * height;
		},
		[](const int&)
		{
		});

	height = 5;

	ASSERT_EQ(value_of(area), 15);
}

TEST_F(test_property, accessor_assignment_accepts_value_convertible_to_resource)
{
	std::string stored;
	utility::accessor_property<std::string> text([&stored]()
		{
			return stored;
		},
		[&stored](const std::string& new_text)
		{
			stored = new_text;
		});

	text = "literal";

	ASSERT_EQ(stored, "literal");
}

TEST_F(test_property, assignment_from_accessor_property_writes_its_value_through_setter)
{
	backing_store source_store{ 7, 0 };
	backing_store target_store;
	const auto source = source_store.make_property();
	auto target = target_store.make_property();

	target = source;

	ASSERT_EQ(target_store.value, 7);
	ASSERT_EQ(target_store.writes, 1);
}

TEST_F(test_property, assignment_from_accessor_property_keeps_accessors_of_target)
{
	backing_store source_store;
	backing_store target_store;
	const auto source = source_store.make_property();
	auto target = target_store.make_property();

	target = source;
	target = 42;

	ASSERT_EQ(target_store.value, 42);
	ASSERT_EQ(source_store.value, 0);
}

TEST_F(test_property, move_assignment_from_accessor_property_writes_its_value_and_leaves_source)
{
	backing_store source_store{ 7, 0 };
	backing_store target_store;
	auto source = source_store.make_property();
	auto target = target_store.make_property();

	target = std::move(source);

	ASSERT_EQ(target_store.value, 7);
	ASSERT_EQ(source_store.value, 7);
}

TEST_F(test_property, accessor_property_is_not_copied_or_moved)
{
	using bound = utility::accessor_property<int>;

	static_assert(!std::is_copy_constructible_v<bound>);
	static_assert(!std::is_move_constructible_v<bound>);
	static_assert(!std::is_copy_constructible_v<guarded_accessor_owner>);
}

TEST_F(test_property, accessor_property_gives_no_way_to_write_behind_setter)
{
	using bound = utility::accessor_property<std::vector<int>>;

	static_assert(!std::is_convertible_v<bound&, std::vector<int>&>);
	static_assert(std::is_same_v<decltype(std::declval<bound&>().operator->().operator->()), const std::vector<int>*>);
	static_assert(std::is_same_v<decltype(&std::declval<bound&>()), bound*>);
}

TEST_F(test_property, accessor_property_converts_to_bool_of_value_from_getter)
{
	backing_store store;
	const auto value = store.make_property();

	const bool before = static_cast<bool>(value);
	store.value = 3;

	ASSERT_FALSE(before);
	ASSERT_TRUE(static_cast<bool>(value));
}

TEST_F(test_property, accessor_property_converts_to_bool_of_value_that_converts_only_explicitly)
{
	std::optional<int> stored;
	const utility::accessor_property<std::optional<int>> value([&stored]()
		{
			return stored;
		},
		[](const std::optional<int>&)
		{
		});

	const bool before = static_cast<bool>(value);
	stored = 3;

	ASSERT_FALSE(before);
	ASSERT_TRUE(static_cast<bool>(value));
}

TEST_F(test_property, arrow_of_accessor_property_reaches_member_of_value_from_getter)
{
	const std::string stored = "text";
	const utility::accessor_property<std::string> text([&stored]()
		{
			return stored;
		},
		[](const std::string&)
		{
		});

	ASSERT_EQ(text->size(), std::size_t{ 4 });
}

TEST_F(test_property, arrow_of_pointer_accessor_property_reaches_pointee)
{
	std::string pointee = "text";
	const utility::accessor_property<std::string*> text([&pointee]()
		{
			return &pointee;
		},
		[](std::string* const&)
		{
		});

	text->push_back('s');

	ASSERT_EQ(pointee, "texts");
}

TEST_F(test_property, property_adds_nothing_to_its_value)
{
	static_assert(sizeof(utility::property<int>) == sizeof(int));
	static_assert(sizeof(guarded_owner::guarded_property) == sizeof(std::vector<int>));
	static_assert(!std::has_virtual_destructor_v<utility::property<int>>);
}

TEST_F(test_property, property_converts_to_bool_of_its_value)
{
	const utility::property<int> non_zero(5);
	const utility::property<int> zero(0);

	ASSERT_TRUE(static_cast<bool>(non_zero));
	ASSERT_FALSE(static_cast<bool>(zero));
}

TEST_F(test_property, property_converts_to_bool_of_value_that_converts_only_explicitly)
{
	const utility::property<std::shared_ptr<int>> filled(std::make_shared<int>(5));
	const utility::property<std::shared_ptr<int>> empty;

	ASSERT_TRUE(static_cast<bool>(filled));
	ASSERT_FALSE(static_cast<bool>(empty));
}

TEST_F(test_property, property_is_built_only_from_what_builds_its_value)
{
	static_assert(std::is_constructible_v<utility::property<int>, int>);
	static_assert(std::is_constructible_v<utility::property<std::string>, const char*>);
	static_assert(!std::is_constructible_v<utility::property<int>, std::string>);
}

TEST_F(test_property, mutable_reference_writes_into_stored_value)
{
	utility::property<int> value(5);

	int& reference = value;
	reference = 7;

	ASSERT_EQ(value_of(value), 7);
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
	const utility::accessor_property<int> value([]() -> int
		{
			throw std::runtime_error("getter");
		},
		[](const int&)
		{
		});

	ASSERT_THROW(static_cast<void>(static_cast<int>(value)), std::runtime_error);
	ASSERT_THROW(static_cast<void>(static_cast<bool>(value)), std::runtime_error);
}

TEST_F(test_property, throw_from_setter_reaches_caller)
{
	utility::accessor_property<int> value([]()
		{
			return 0;
		},
		[](const int&)
		{
			throw std::runtime_error("setter");
		});

	ASSERT_THROW(value = 5, std::runtime_error);
	ASSERT_THROW(value.set(5), std::runtime_error);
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

TEST_F(test_property, accessor_property_with_private_setter_hides_writing_from_others)
{
	using open = utility::accessor_property<int>;
	using guarded = utility::accessor_property<int, guarded_accessor_owner>;

	static_assert(settable<open, int>);
	static_assert(std::is_assignable_v<open&, int>);
	static_assert(std::is_copy_assignable_v<open>);
	static_assert(std::is_constructible_v<open, int (*)(), void (*)(const int&)>);
	static_assert(!settable<guarded, int>);
	static_assert(!std::is_assignable_v<guarded&, int>);
	static_assert(!std::is_copy_assignable_v<guarded>);
	static_assert(!std::is_constructible_v<guarded, int (*)(), void (*)(const int&)>);
	static_assert(std::is_convertible_v<const guarded&, int>);
}

TEST_F(test_property, accessor_property_with_private_getter_hides_reading_from_others)
{
	using open = utility::accessor_property<int>;
	using hidden = utility::accessor_property<int, utility::public_access, guarded_accessor_owner>;

	static_assert(std::is_convertible_v<const open&, int>);
	static_assert(arrow_reachable<const open&>);
	static_assert(!std::is_convertible_v<const hidden&, int>);
	static_assert(!std::is_constructible_v<bool, const hidden&>);
	static_assert(!arrow_reachable<const hidden&>);
	static_assert(std::is_assignable_v<hidden&, int>);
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

TEST_F(test_property, owner_moves_property_with_private_setter)
{
	guarded_owner source(std::vector<int>{ 1, 2, 3 });
	guarded_owner target;

	target = std::move(source);

	ASSERT_EQ(target.read(), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(source.read().empty());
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

TEST_F(test_property, owner_sets_private_accessor_property)
{
	guarded_accessor_owner owner;

	owner.set(5);

	ASSERT_EQ(owner.stored, 10);
}

TEST_F(test_property, owner_assigns_private_accessor_property_from_another)
{
	guarded_accessor_owner source;
	guarded_accessor_owner target;
	source.assign(3);

	target.assign_from(source);

	ASSERT_EQ(target.stored, 12);
}

TEST_F(test_property, owner_move_assigns_private_accessor_property_from_another)
{
	guarded_accessor_owner source;
	guarded_accessor_owner target;
	source.assign(3);

	target.move_assign_from(std::move(source));

	ASSERT_EQ(target.stored, 12);
}

TEST_F(test_property, owner_converts_private_accessor_property_to_bool)
{
	guarded_accessor_owner owner;

	const bool set_before = owner.is_set();
	owner.assign(1);

	ASSERT_FALSE(set_before);
	ASSERT_TRUE(owner.is_set());
}

TEST_F(test_property, owner_reaches_member_through_arrow_of_private_accessor_property)
{
	const guarded_text_owner owner("text");

	ASSERT_EQ(owner.length(), std::size_t{ 4 });
}

TEST_F(test_property, owner_reaches_pointee_through_arrow_of_private_pointer_accessor_property)
{
	const guarded_pointer_accessor_owner owner("text");

	ASSERT_EQ(owner.length(), std::size_t{ 4 });
}

TEST_F(test_property, explicit_conversion_of_resource_stays_explicit)
{
	using numbers = utility::property<std::vector<int>>;

	static_assert(!std::is_convertible_v<int, numbers>);
	static_assert(!std::is_assignable_v<numbers&, int>);
	static_assert(std::is_constructible_v<numbers, int>);
	static_assert(std::is_convertible_v<std::vector<int>, numbers>);
	static_assert(!std::is_assignable_v<utility::property<std::unique_ptr<int>>&, int*>);
}

TEST_F(test_property, conversion_to_bool_needs_constant_resource)
{
	static_assert(!std::is_constructible_v<bool, const utility::property<mutable_flag>&>);
	static_assert(std::is_constructible_v<bool, const utility::property<std::optional<int>>&>);
}

TEST_F(test_property, arrow_reaches_member_of_constant_resource)
{
	const utility::property<const std::string> name(std::string("abc"));

	ASSERT_EQ(name->size(), std::size_t{ 3 });
}

TEST_F(test_property, operations_follow_resource)
{
	static_assert(!std::is_default_constructible_v<utility::property<without_default>>);
	static_assert(std::is_default_constructible_v<utility::property<const int>>);
	static_assert(!std::is_move_constructible_v<utility::property<pinned>>);
	static_assert(!std::is_move_assignable_v<utility::property<pinned>>);
	static_assert(!std::is_copy_assignable_v<utility::property<std::unique_ptr<int>>>);
	static_assert(!std::is_assignable_v<utility::property<std::unique_ptr<int>>&, std::unique_ptr<int>&>);
	static_assert(std::is_assignable_v<utility::property<std::unique_ptr<int>>&, std::unique_ptr<int>>);
}

} // namespace
} // namespace framework_tests
