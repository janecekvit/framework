#include "janecekvit/utility/numeric.h"

#include <cstddef>
#include <gtest/gtest.h>

using namespace janecekvit;

namespace framework_tests
{
class test_numeric : public ::testing::Test
{
};

TEST_F(test_numeric, TestNumeric)
{
	ASSERT_EQ(utility::factorial<5>::value, std::size_t{ 120 });
}

} // namespace framework_tests
