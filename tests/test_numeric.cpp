#include "janecekvit/utility/numeric.h"

#include <cstddef>
#include <gtest/gtest.h>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
template <std::size_t _N>
concept has_factorial = requires { typename utility::factorial<_N>; };

class test_numeric : public ::testing::Test
{
};

TEST_F(test_numeric, factorial_of_five_is_120)
{
	ASSERT_EQ(utility::factorial<5>::value, std::size_t{ 120 });
}

TEST_F(test_numeric, factorial_that_overflows_is_rejected)
{
	constexpr std::size_t largest_argument = sizeof(std::size_t) == 8 ? 20 : 12;
	const bool takes_largest_argument = has_factorial<largest_argument>;
	const bool takes_overflowing_argument = has_factorial<largest_argument + 1>;

	ASSERT_TRUE(takes_largest_argument);
	ASSERT_FALSE(takes_overflowing_argument);
}

} // namespace
} // namespace framework_tests
