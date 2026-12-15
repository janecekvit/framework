#include "janecekvit/memory/not_null_ptr.h"

#include <gtest/gtest.h>
#include <list>
#include <memory>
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

class test_not_null_ptr : public ::testing::Test
{
};

TEST_F(test_not_null_ptr, raw_ptr)
{
	auto raw_value = new int(5);
	memory::not_null_ptr<int*> ptr(raw_value, memory::owning);
	ASSERT_EQ(*ptr, 5);

	*ptr = 10;
	ASSERT_EQ(*ptr.get(), 10);

	ASSERT_EQ(ptr, raw_value);
	ASSERT_NE(ptr, nullptr);

	constexpr int* null_pointer = nullptr;
	ASSERT_THROW(memory::not_null_ptr<int*> rejected(null_pointer, memory::owning), std::exception);
}

TEST_F(test_not_null_ptr, raw_ptr_deallocate_manually)
{
	auto raw_value = new int(5);
	memory::not_null_ptr<int*> ptr(raw_value, nullptr);
	ASSERT_EQ(*ptr, 5);

	*ptr = 10;
	ASSERT_EQ(*ptr.get(), 10);

	ASSERT_EQ(ptr, raw_value);
	ASSERT_NE(ptr, nullptr);

	constexpr int* null_pointer = nullptr;
	ASSERT_THROW(memory::not_null_ptr<int*> rejected(null_pointer, memory::non_owning), std::exception);

	delete raw_value;
}

TEST_F(test_not_null_ptr, shared_ptr)
{
	auto list = std::make_shared<std::list<int>>(5);
	memory::not_null_ptr<std::shared_ptr<std::list<int>>> ptr(list);
	ASSERT_EQ((*ptr).size(), 5);

	(*ptr).emplace_back(10);
	ASSERT_EQ(ptr.get()->size(), 6);

	ASSERT_EQ(ptr->size(), 6);
	ASSERT_NE(ptr, nullptr);

	std::shared_ptr<int> null_pointer = nullptr;
	ASSERT_THROW(memory::not_null_ptr<std::shared_ptr<int>> rejected(null_pointer), std::exception);
}

TEST_F(test_not_null_ptr, unique_ptr)
{
	auto list = std::make_unique<std::list<int>>(5);
	memory::not_null_ptr<std::unique_ptr<std::list<int>>> ptr(std::move(list));
	ASSERT_EQ((*ptr).size(), 5);

	(*ptr).emplace_back(10);
	ASSERT_EQ(ptr.get()->size(), 6);

	ASSERT_EQ(ptr->size(), 6);
	ASSERT_NE(ptr, nullptr);

	std::unique_ptr<int> null_pointer = nullptr;
	ASSERT_THROW(memory::not_null_ptr<std::unique_ptr<int>> rejected(std::move(null_pointer)), std::exception);
}

TEST_F(test_not_null_ptr, raw_ptr_in_place)
{
	auto ptr = memory::make_not_null_ptr<std::list<int>>(5);
	ASSERT_EQ((*ptr).size(), 5);
}

TEST_F(test_not_null_ptr, shared_ptr_in_place)
{
	auto ptr = memory::make_not_null_ptr<std::shared_ptr<std::list<int>>>(5);
	ASSERT_EQ((*ptr).size(), 5);
}

TEST_F(test_not_null_ptr, unique_ptr_in_place)
{
	auto ptr = memory::make_not_null_ptr<std::unique_ptr<std::list<int>>>(5);
	ASSERT_EQ((*ptr).size(), 5);
}

TEST_F(test_not_null_ptr, raw_ptr_copy_shares_ownership)
{
	int deletes = 0;
	{
		memory::not_null_ptr<int*> ptr(new int(5), [&deletes](int* pointer)
			{
				delete pointer;
				deletes++;
			});
		{
			auto copy = ptr;
			ASSERT_EQ(*copy, 5);
		}
		ASSERT_EQ(deletes, 0);
		ASSERT_EQ(*ptr, 5);
	}
	ASSERT_EQ(deletes, 1);
}

TEST_F(test_not_null_ptr, raw_ptr_swap_transfers_ownership)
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

	ASSERT_EQ(deleted.size(), size_t{ 1 });
	ASSERT_NE(deleted.front(), first.get());
	ASSERT_EQ(*first, 2);
}

TEST_F(test_not_null_ptr, shared_ptr_move_keeps_source_not_null)
{
	memory::not_null_ptr<std::shared_ptr<int>> source(std::make_shared<int>(5));
	auto target = std::move(source);

	ASSERT_NE(source.get(), nullptr);
	ASSERT_EQ(*source, 5);
	ASSERT_EQ(*target, 5);
}

TEST_F(test_not_null_ptr, comparison)
{
	auto first = memory::make_not_null_ptr<std::shared_ptr<int>>(1);
	auto second = first;
	auto third = memory::make_not_null_ptr<std::shared_ptr<int>>(1);

	ASSERT_EQ(first, second);
	ASSERT_NE(first, third);
	ASSERT_TRUE(first < third || third < first);
}

TEST_F(test_not_null_ptr, shared_ptr_in_place_without_arguments)
{
	auto ptr = memory::make_not_null_ptr<std::shared_ptr<std::list<int>>>();
	ASSERT_TRUE(ptr->empty());
}

TEST_F(test_not_null_ptr, unique_ptr_is_not_movable)
{
	static_assert(!std::is_move_constructible_v<memory::not_null_ptr<std::unique_ptr<int>>>);
	static_assert(!std::is_move_assignable_v<memory::not_null_ptr<std::unique_ptr<int>>>);
}

TEST_F(test_not_null_ptr, raw_ptr_non_owning_keeps_stack_object)
{
	int stack_value = 5;
	{
		memory::not_null_ptr<int*> ptr(&stack_value, memory::non_owning);
		auto copy = ptr;
		*copy = 10;
	}

	ASSERT_EQ(stack_value, 10);
}

TEST_F(test_not_null_ptr, raw_ptr_non_owning_deduces_pointer_type)
{
	int stack_value = 5;
	memory::not_null_ptr ptr(&stack_value, memory::non_owning);

	constexpr bool deduced_raw_pointer = std::is_same_v<decltype(ptr), memory::not_null_ptr<int*>>;

	ASSERT_TRUE(deduced_raw_pointer);
}

TEST_F(test_not_null_ptr, raw_ptr_arrow_reaches_member)
{
	std::list<int> stack_list{ 1, 2 };
	memory::not_null_ptr<std::list<int>*> ptr(&stack_list, memory::non_owning);

	ASSERT_EQ(ptr->size(), size_t{ 2 });
}

TEST_F(test_not_null_ptr, raw_ptr_owning_deletes_once)
{
	int destroyed = 0;
	{
		memory::not_null_ptr<destruction_counter*> ptr(new destruction_counter{ destroyed }, memory::owning);
		auto copy = ptr;
	}

	ASSERT_EQ(destroyed, 1);
}

TEST_F(test_not_null_ptr, null_pointer_message_names_not_null_ptr)
{
	constexpr int* null_pointer = nullptr;
	try
	{
		memory::not_null_ptr<int*> rejected(null_pointer, memory::non_owning);
		FAIL();
	}
	catch (const exception::narrow_exception& thrown)
	{
		ASSERT_TRUE(std::string_view(thrown.what()).ends_with("Null pointer assignment to not_null_ptr"));
	}
}

TEST_F(test_not_null_ptr, make_required_non_owning_keeps_stack_object)
{
	int destroyed = 0;
	destruction_counter counter{ destroyed };
	{
		const auto ptr = memory::make_required<destruction_counter*>(&counter, memory::non_owning);
		ASSERT_EQ(ptr.get(), &counter);
	}

	ASSERT_EQ(destroyed, 0);
}

TEST_F(test_not_null_ptr, make_required_owning_deletes_once)
{
	int destroyed = 0;
	{
		const auto ptr = memory::make_required<destruction_counter*>(new destruction_counter{ destroyed }, memory::owning);
		ASSERT_EQ(destroyed, 0);
	}

	ASSERT_EQ(destroyed, 1);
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
