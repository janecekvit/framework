#include "janecekvit/memory/recast.h"

#include <gtest/gtest.h>
#include <memory>
#include <utility>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct base
{
	virtual ~base() = default;
};

struct derived : public base
{
};

template <class _From, class _To>
concept can_recast = requires(std::unique_ptr<_From> item) { memory::recast<_From, _To>(std::move(item)); };

class test_recast : public ::testing::Test
{
};

TEST_F(test_recast, recast_moves_same_object_to_other_pointer_type)
{
	auto derived_pointer = std::make_unique<derived>();
	const base* const object = derived_pointer.get();

	auto base_pointer = memory::recast<derived, base>(std::move(derived_pointer));
	ASSERT_EQ(derived_pointer.get(), nullptr);
	ASSERT_EQ(base_pointer.get(), object);

	auto recast_back = memory::recast<base, derived>(std::move(base_pointer));
	ASSERT_EQ(base_pointer.get(), nullptr);
	ASSERT_EQ(recast_back.get(), object);
}

TEST_F(test_recast, empty_pointer_gives_empty_pointer)
{
	std::unique_ptr<base> empty;

	const auto result = memory::recast<base, derived>(std::move(empty));

	ASSERT_EQ(result.get(), nullptr);
}

TEST_F(test_recast, recast_to_unrelated_derived_throws_and_keeps_ownership)
{
	struct other_derived : public base
	{
	};

	std::unique_ptr<base> base_pointer = std::make_unique<derived>();
	ASSERT_THROW((std::ignore = memory::recast<base, other_derived>(std::move(base_pointer))), std::bad_cast);
	ASSERT_TRUE(static_cast<bool>(base_pointer));
}

TEST_F(test_recast, casts_that_dynamic_cast_cannot_make_are_rejected)
{
	struct plain_base
	{
	};

	struct plain_derived : public plain_base
	{
	};

	static_assert(!can_recast<plain_base, plain_derived>);
	static_assert(can_recast<plain_derived, plain_base>);
	static_assert(!can_recast<const base, derived>);
	static_assert(can_recast<base, derived>);
}

} // namespace
} // namespace framework_tests
