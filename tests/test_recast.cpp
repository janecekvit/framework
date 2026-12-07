#include "janecekvit/memory/recast.h"

#include <gtest/gtest.h>
#include <memory>

using namespace janecekvit;

namespace framework_tests
{
class test_recast : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
	}
};

TEST_F(test_recast, TestRecast)
{
	struct base
	{
		virtual ~base() = default;
	};

	struct derived : public base
	{
	};

	auto ptr = std::make_unique<derived>();
	ASSERT_TRUE(static_cast<bool>(ptr));

	auto ptr2 = memory::recast<derived, base>(std::move(ptr));
	ASSERT_FALSE(static_cast<bool>(ptr));
	ASSERT_TRUE(static_cast<bool>(ptr2));

	auto ptr3 = memory::recast<base, derived>(std::move(ptr2));
	ASSERT_FALSE(static_cast<bool>(ptr));
	ASSERT_FALSE(static_cast<bool>(ptr2));
	ASSERT_TRUE(static_cast<bool>(ptr3));
}

} // namespace framework_tests
