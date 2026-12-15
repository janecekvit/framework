#include "janecekvit/compatibility/compiler_support.h"

#include <gtest/gtest.h>

namespace framework_tests
{
namespace
{

class test_compiler_support : public ::testing::Test
{
};

TEST_F(test_compiler_support, prefixed_feature_macros_match_legacy_names)
{
#if defined(JANECEKVIT_HAS_JTHREAD)
	constexpr bool prefixed_jthread = true;
#else
	constexpr bool prefixed_jthread = false;
#endif
#if defined(HAS_JTHREAD)
	constexpr bool legacy_jthread = true;
#else
	constexpr bool legacy_jthread = false;
#endif
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	constexpr bool prefixed_format = true;
#else
	constexpr bool prefixed_format = false;
#endif
#if defined(HAS_STD_FORMAT)
	constexpr bool legacy_format = true;
#else
	constexpr bool legacy_format = false;
#endif

	ASSERT_EQ(prefixed_jthread, legacy_jthread);
	ASSERT_EQ(prefixed_format, legacy_format);
}

} // namespace
} // namespace framework_tests
