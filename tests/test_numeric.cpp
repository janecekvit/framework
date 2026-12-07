#include "janecekvit/utility/numeric.h"

#include <gtest/gtest.h>

using namespace janecekvit;

namespace framework_tests
{
class test_numeric : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
	}
};

TEST_F(test_numeric, TestNumeric)
{
	auto result = utility::factorial<5>();
	ASSERT_EQ(result.value, (size_t) 120);
}

} // namespace framework_tests
