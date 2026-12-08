#include "janecekvit/memory/recast.h"

#include <gtest/gtest.h>
#include <memory>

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
} // namespace

class test_recast : public ::testing::Test
{
};

TEST_F(test_recast, TestRecast)
{
	auto derived_pointer = std::make_unique<derived>();
	ASSERT_TRUE(static_cast<bool>(derived_pointer));

	auto base_pointer = memory::recast<derived, base>(std::move(derived_pointer));
	ASSERT_FALSE(static_cast<bool>(derived_pointer));
	ASSERT_TRUE(static_cast<bool>(base_pointer));

	auto recast_back = memory::recast<base, derived>(std::move(base_pointer));
	ASSERT_FALSE(static_cast<bool>(base_pointer));
	ASSERT_TRUE(static_cast<bool>(recast_back));
}

TEST_F(test_recast, TestRecastToUnrelatedDerivedThrowsAndKeepsOwnership)
{
	struct other_derived : public base
	{
	};

	std::unique_ptr<base> base_pointer = std::make_unique<derived>();
	ASSERT_THROW((std::ignore = memory::recast<base, other_derived>(std::move(base_pointer))), std::bad_cast);
	ASSERT_TRUE(static_cast<bool>(base_pointer));
}

} // namespace framework_tests
