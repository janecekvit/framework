#include "janecekvit/memory/not_null_ptr.h"

#include <array>
#include <gtest/gtest.h>
#include <list>
#include <memory>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct destruction_counter
{
	int& destroyed;

	~destruction_counter()
	{
		++destroyed;
	}
};

struct shape
{
	int sides = 0;
};

struct square : shape
{
	square()
		: shape{ 4 }
	{
	}
};

struct shape_handle
{
	shape_handle(shape* target)
		: pointer(target)
	{
	}

	shape& operator*() const
	{
		return *pointer;
	}

	shape* operator->() const
	{
		return pointer;
	}

	explicit operator bool() const
	{
		return pointer != nullptr;
	}

	shape* pointer = nullptr;
};

template <class _Pointer>
concept subscriptable = requires(_Pointer pointer) {
	pointer[0];
};

template <class _Wrapper>
concept replaceable_through_get = requires(_Wrapper wrapper) {
	wrapper.get() = nullptr;
};

template <class _Wrapper>
concept resettable_through_get = requires(_Wrapper wrapper) {
	wrapper.get().reset();
};

template <class _Pointee, class... _Args>
concept can_make_not_null = requires(_Args&&... args) { memory::make_not_null_ptr<_Pointee>(std::forward<_Args>(args)...); };

class test_not_null_ptr : public ::testing::Test
{
};

TEST_F(test_not_null_ptr, owning_raw_pointer_is_deleted_once_after_last_copy)
{
	int destroyed = 0;
	{
		memory::not_null_ptr<destruction_counter*> ptr(new destruction_counter{ destroyed }, memory::owning);
		{
			auto copy = ptr;
		}
		ASSERT_EQ(destroyed, 0);
	}

	ASSERT_EQ(destroyed, 1);
}

TEST_F(test_not_null_ptr, non_owning_raw_pointer_is_never_deleted)
{
	int destroyed = 0;
	destruction_counter counter{ destroyed };
	{
		memory::not_null_ptr<destruction_counter*> ptr(&counter, memory::non_owning);
		auto copy = ptr;
	}

	ASSERT_EQ(destroyed, 0);
}

TEST_F(test_not_null_ptr, raw_pointer_with_null_deleter_is_left_to_caller)
{
	int destroyed = 0;
	auto raw_counter = new destruction_counter{ destroyed };
	{
		memory::not_null_ptr<destruction_counter*> ptr(raw_counter, nullptr);
	}
	const int destroyed_by_wrapper = destroyed;
	delete raw_counter;

	ASSERT_EQ(destroyed_by_wrapper, 0);
}

TEST_F(test_not_null_ptr, custom_deleter_gets_pointer_once_after_last_copy)
{
	int value = 5;
	std::vector<int*> deleted;
	{
		memory::not_null_ptr<int*> ptr(&value, [&deleted](int* pointer)
			{
				deleted.emplace_back(pointer);
			});
		{
			auto copy = ptr;
		}
		ASSERT_TRUE(deleted.empty());
	}

	ASSERT_EQ(deleted, std::vector<int*>{ &value });
}

TEST_F(test_not_null_ptr, dereference_reads_and_writes_pointee)
{
	int value = 5;
	const memory::not_null_ptr<int*> ptr(&value, memory::non_owning);

	*ptr = *ptr + 5;

	ASSERT_EQ(value, 10);
}

TEST_F(test_not_null_ptr, get_returns_wrapped_pointer)
{
	int value = 5;
	const memory::not_null_ptr<int*> ptr(&value, memory::non_owning);

	ASSERT_EQ(ptr.get(), &value);
}

TEST_F(test_not_null_ptr, wrapped_pointer_cannot_be_replaced_through_get)
{
	static_assert(!replaceable_through_get<memory::not_null_ptr<int*>&>);
	static_assert(!replaceable_through_get<memory::not_null_ptr<std::shared_ptr<int>>&>);
	static_assert(!resettable_through_get<memory::not_null_ptr<std::shared_ptr<int>>&>);
	static_assert(!resettable_through_get<memory::not_null_ptr<std::unique_ptr<int>>&>);
}

TEST_F(test_not_null_ptr, wrapper_converts_to_wrapped_pointer)
{
	int value = 5;
	const memory::not_null_ptr<int*> ptr(&value, memory::non_owning);

	int* const converted = ptr;

	ASSERT_EQ(converted, &value);
}

TEST_F(test_not_null_ptr, arrow_reaches_member_through_raw_pointer)
{
	std::list<int> items{ 1, 2 };
	const memory::not_null_ptr<std::list<int>*> ptr(&items, memory::non_owning);

	ASSERT_EQ(ptr->size(), std::size_t{ 2 });
}

TEST_F(test_not_null_ptr, arrow_reaches_member_through_shared_pointer)
{
	const memory::not_null_ptr<std::shared_ptr<std::list<int>>> ptr(std::make_shared<std::list<int>>(2));

	ASSERT_EQ(ptr->size(), std::size_t{ 2 });
}

TEST_F(test_not_null_ptr, arrow_reaches_member_through_unique_pointer)
{
	const memory::not_null_ptr<std::unique_ptr<std::list<int>>> ptr(std::make_unique<std::list<int>>(2));

	ASSERT_EQ(ptr->size(), std::size_t{ 2 });
}

TEST_F(test_not_null_ptr, wrapper_of_shared_pointer_shares_pointee)
{
	const auto shared_value = std::make_shared<int>(5);

	const memory::not_null_ptr<std::shared_ptr<int>> ptr(shared_value);

	ASSERT_EQ(ptr.get(), shared_value);
}

TEST_F(test_not_null_ptr, null_raw_pointer_with_owning_tag_throws)
{
	constexpr int* null_pointer = nullptr;

	ASSERT_THROW(memory::not_null_ptr<int*> rejected(null_pointer, memory::owning), exception::exception);
}

TEST_F(test_not_null_ptr, null_raw_pointer_with_non_owning_tag_throws)
{
	constexpr int* null_pointer = nullptr;

	ASSERT_THROW(memory::not_null_ptr<int*> rejected(null_pointer, memory::non_owning), exception::exception);
}

TEST_F(test_not_null_ptr, null_raw_pointer_with_deleter_throws_without_calling_deleter)
{
	constexpr int* null_pointer = nullptr;
	int deleter_calls = 0;
	const auto deleter = [&deleter_calls](int*)
	{
		++deleter_calls;
	};

	ASSERT_THROW(memory::not_null_ptr<int*> rejected(null_pointer, deleter), exception::exception);
	ASSERT_EQ(deleter_calls, 0);
}

TEST_F(test_not_null_ptr, null_shared_pointer_throws)
{
	const std::shared_ptr<int> null_pointer;

	ASSERT_THROW(memory::not_null_ptr<std::shared_ptr<int>> rejected(null_pointer), exception::exception);
}

TEST_F(test_not_null_ptr, null_unique_pointer_throws)
{
	std::unique_ptr<int> null_pointer;

	ASSERT_THROW(memory::not_null_ptr<std::unique_ptr<int>> rejected(std::move(null_pointer)), exception::exception);
}

TEST_F(test_not_null_ptr, null_pointer_message_names_not_null_ptr)
{
	constexpr int* null_pointer = nullptr;
	try
	{
		memory::not_null_ptr<int*> rejected(null_pointer, memory::non_owning);
		FAIL();
	}
	catch (const exception::exception& thrown)
	{
		ASSERT_TRUE(std::string_view(thrown.what()).ends_with("Null pointer assignment to not_null_ptr"));
	}
}

TEST_F(test_not_null_ptr, null_pointer_literal_is_rejected_by_compiler)
{
	static_assert(!std::is_constructible_v<memory::not_null_ptr<int*>, std::nullptr_t>);
	static_assert(!std::is_constructible_v<memory::not_null_ptr<int*>, std::nullptr_t, memory::owning_t>);
	static_assert(!std::is_constructible_v<memory::not_null_ptr<std::shared_ptr<int>>, std::nullptr_t>);
	static_assert(!std::is_assignable_v<memory::not_null_ptr<int*>&, std::nullptr_t>);
	static_assert(!std::is_default_constructible_v<memory::not_null_ptr<int*>>);
}

TEST_F(test_not_null_ptr, subscript_is_rejected_by_compiler)
{
	static_assert(subscriptable<int*>);
	static_assert(!subscriptable<memory::not_null_ptr<int*>>);
}

TEST_F(test_not_null_ptr, wrapper_never_equals_null)
{
	int value = 5;
	const memory::not_null_ptr<int*> ptr(&value, memory::non_owning);

	ASSERT_NE(ptr, nullptr);
}

TEST_F(test_not_null_ptr, wrappers_of_same_object_are_equal)
{
	int value = 5;
	const memory::not_null_ptr<int*> first(&value, memory::non_owning);
	const memory::not_null_ptr<int*> second(&value, memory::non_owning);

	ASSERT_EQ(first, second);
}

TEST_F(test_not_null_ptr, wrappers_of_different_objects_are_not_equal)
{
	std::array<int, 2> values{ 5, 5 };
	const memory::not_null_ptr<int*> first(&values[0], memory::non_owning);
	const memory::not_null_ptr<int*> second(&values[1], memory::non_owning);

	ASSERT_NE(first, second);
}

TEST_F(test_not_null_ptr, order_of_wrappers_follows_addresses_of_pointees)
{
	std::array<int, 2> values{ 5, 5 };
	const memory::not_null_ptr<int*> lower(&values[0], memory::non_owning);
	const memory::not_null_ptr<int*> higher(&values[1], memory::non_owning);

	ASSERT_LT(lower, higher);
	ASSERT_GT(higher, lower);
}

TEST_F(test_not_null_ptr, swap_exchanges_pointers_with_their_deleters)
{
	std::vector<int*> deleted;
	auto deleter = [&deleted](int* pointer)
	{
		deleted.emplace_back(pointer);
		delete pointer;
	};

	memory::not_null_ptr<int*> first(new int(1), deleter);
	{
		memory::not_null_ptr<int*> second(new int(2), deleter);
		swap(first, second);
	}

	ASSERT_EQ(deleted.size(), std::size_t{ 1 });
	ASSERT_NE(deleted.front(), first.get());
	ASSERT_EQ(*first, 2);
}

TEST_F(test_not_null_ptr, move_of_shared_pointer_wrapper_leaves_source_not_null)
{
	memory::not_null_ptr<std::shared_ptr<int>> source(std::make_shared<int>(5));

	auto target = std::move(source);

	ASSERT_NE(source.get(), nullptr);
	ASSERT_EQ(source.get(), target.get());
}

TEST_F(test_not_null_ptr, wrapper_of_shared_pointer_to_derived_converts_to_wrapper_of_base)
{
	const auto derived = memory::make_not_null_ptr<std::shared_ptr<square>>();

	const memory::not_null_ptr<std::shared_ptr<shape>> base = derived;

	ASSERT_EQ(base.get().get(), derived.get().get());
	ASSERT_EQ(base->sides, 4);
}

TEST_F(test_not_null_ptr, wrapper_of_raw_pointer_to_derived_converts_and_shares_ownership)
{
	int deleted = 0;
	{
		std::optional<memory::not_null_ptr<shape*>> base;
		{
			const memory::not_null_ptr<square*> derived(new square, [&deleted](square* pointer)
				{
					delete pointer;
					++deleted;
				});
			base.emplace(derived);
		}

		ASSERT_EQ(deleted, 0);
	}

	ASSERT_EQ(deleted, 1);
}

TEST_F(test_not_null_ptr, wrapper_converts_only_the_way_its_pointer_does)
{
	using shared_base = memory::not_null_ptr<std::shared_ptr<shape>>;
	using shared_derived = memory::not_null_ptr<std::shared_ptr<square>>;
	using unique_base = memory::not_null_ptr<std::unique_ptr<shape>>;
	using unique_derived = memory::not_null_ptr<std::unique_ptr<square>>;

	static_assert(std::is_convertible_v<shared_derived, shared_base>);
	static_assert(std::is_convertible_v<memory::not_null_ptr<square*>, memory::not_null_ptr<shape*>>);
	static_assert(!std::is_constructible_v<shared_derived, shared_base>);
	static_assert(!std::is_constructible_v<memory::not_null_ptr<square*>, memory::not_null_ptr<shape*>>);
	static_assert(!std::is_constructible_v<unique_base, const unique_derived&>);
	static_assert(std::is_convertible_v<shape*, shape_handle>);
	static_assert(!std::is_constructible_v<memory::not_null_ptr<shape_handle>, const memory::not_null_ptr<shape*>&>);
}

TEST_F(test_not_null_ptr, wrapper_of_unique_pointer_is_neither_copied_nor_moved)
{
	using unique_wrapper = memory::not_null_ptr<std::unique_ptr<int>>;

	static_assert(!std::is_copy_constructible_v<unique_wrapper>);
	static_assert(!std::is_move_constructible_v<unique_wrapper>);
	static_assert(!std::is_copy_assignable_v<unique_wrapper>);
	static_assert(!std::is_move_assignable_v<unique_wrapper>);
}

TEST_F(test_not_null_ptr, non_owning_tag_deduces_raw_pointer_type)
{
	int value = 5;

	memory::not_null_ptr ptr(&value, memory::non_owning);

	static_assert(std::is_same_v<decltype(ptr), memory::not_null_ptr<int*>>);
}

TEST_F(test_not_null_ptr, make_not_null_ptr_of_plain_type_builds_object_from_arguments)
{
	const auto ptr = memory::make_not_null_ptr<std::list<int>>(std::size_t{ 5 }, 7);

	ASSERT_EQ(*ptr, std::list<int>(5, 7));
}

TEST_F(test_not_null_ptr, make_not_null_ptr_of_plain_type_deletes_object_once)
{
	int destroyed = 0;
	{
		const auto ptr = memory::make_not_null_ptr<destruction_counter>(destroyed);
		const auto copy = ptr;
	}

	ASSERT_EQ(destroyed, 1);
}

TEST_F(test_not_null_ptr, make_not_null_ptr_of_shared_pointer_builds_object_from_arguments)
{
	const auto ptr = memory::make_not_null_ptr<std::shared_ptr<std::list<int>>>(std::size_t{ 5 }, 7);

	ASSERT_EQ(*ptr, std::list<int>(5, 7));
}

TEST_F(test_not_null_ptr, make_not_null_ptr_of_unique_pointer_builds_object_from_arguments)
{
	const auto ptr = memory::make_not_null_ptr<std::unique_ptr<std::list<int>>>(std::size_t{ 5 }, 7);

	ASSERT_EQ(*ptr, std::list<int>(5, 7));
}

TEST_F(test_not_null_ptr, make_not_null_ptr_without_arguments_builds_default_object)
{
	const auto ptr = memory::make_not_null_ptr<std::shared_ptr<std::list<int>>>();

	ASSERT_TRUE(ptr->empty());
}

TEST_F(test_not_null_ptr, make_required_wraps_given_shared_pointer)
{
	const auto shared_value = std::make_shared<int>(5);

	const auto ptr = memory::make_required<std::shared_ptr<int>>(shared_value);

	ASSERT_EQ(ptr.get(), shared_value);
}

TEST_F(test_not_null_ptr, make_required_of_null_shared_pointer_throws)
{
	const std::shared_ptr<int> null_pointer;

	ASSERT_THROW(static_cast<void>(memory::make_required<std::shared_ptr<int>>(null_pointer)), exception::exception);
}

TEST_F(test_not_null_ptr, make_required_with_non_owning_tag_never_deletes_pointer)
{
	int destroyed = 0;
	destruction_counter counter{ destroyed };
	{
		const auto ptr = memory::make_required<destruction_counter*>(&counter, memory::non_owning);
		ASSERT_EQ(ptr.get(), &counter);
	}

	ASSERT_EQ(destroyed, 0);
}

TEST_F(test_not_null_ptr, make_required_with_owning_tag_deletes_pointer_once)
{
	int destroyed = 0;
	{
		const auto ptr = memory::make_required<destruction_counter*>(new destruction_counter{ destroyed }, memory::owning);
		ASSERT_EQ(destroyed, 0);
	}

	ASSERT_EQ(destroyed, 1);
}

TEST_F(test_not_null_ptr, make_required_with_deleter_gives_pointer_to_deleter)
{
	int value = 5;
	std::vector<int*> deleted;
	{
		const auto ptr = memory::make_required<int*>(&value, [&deleted](int* pointer)
			{
				deleted.emplace_back(pointer);
			});
	}

	ASSERT_EQ(deleted, std::vector<int*>{ &value });
}

TEST_F(test_not_null_ptr, move_only_pointer_is_not_copied_out)
{
	static_assert(!std::is_convertible_v<const memory::not_null_ptr<std::unique_ptr<int>>&, std::unique_ptr<int>>);
	static_assert(std::is_nothrow_convertible_v<const memory::not_null_ptr<std::shared_ptr<int>>&, std::shared_ptr<int>>);
}

TEST_F(test_not_null_ptr, deleter_has_to_take_pointer)
{
	static_assert(!std::is_constructible_v<memory::not_null_ptr<int*>, int*, int>);
	static_assert(std::is_constructible_v<memory::not_null_ptr<int*>, int*, void (*)(int*)>);
}

TEST_F(test_not_null_ptr, only_single_objects_are_made_in_place)
{
	static_assert(!can_make_not_null<int[3]>);
	static_assert(!can_make_not_null<int&, int&>);
	static_assert(can_make_not_null<int, int>);
}

TEST_F(test_not_null_ptr, function_pointers_are_compared)
{
	using function = int (*)();
	const memory::not_null_ptr<function> one(+[]()
		{
			return 1;
		},
		memory::non_owning);
	const memory::not_null_ptr<function> two(+[]()
		{
			return 2;
		},
		memory::non_owning);

	ASSERT_TRUE(one == one);
	ASSERT_FALSE(one == two);
}

TEST_F(test_not_null_ptr, pointer_to_volatile_is_owned)
{
	int deleted = 0;
	int value = 5;
	{
		const memory::not_null_ptr<volatile int*> pointer(&value, [&deleted](volatile int*)
			{
				++deleted;
			});
	}

	ASSERT_EQ(deleted, 1);
}

#if defined(JANECEKVIT_TEST_RAW_POINTER_MAKE_REQUIRED_IS_DEPRECATED)
TEST_F(test_not_null_ptr, raw_pointer_make_required_is_deprecated)
{
	const auto ptr = memory::make_required<int*>(new int(5));
	ASSERT_EQ(*ptr, 5);
}
#endif
} // namespace
} // namespace framework_tests
