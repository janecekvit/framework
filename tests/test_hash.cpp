#include "janecekvit/utility/hash.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <string>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
class test_hash : public ::testing::Test
{
};

TEST_F(test_hash, hash_function)
{
	const std::string text("ano");
	const std::string same_text("ano");
	const std::string other_text("different");
	const int number = 5;
	const int same_number = 5;
	const int other_number = 10;

	const std::size_t hash = utility::hash_combine(text, number);
	const std::size_t same_hash = utility::hash_combine(same_text, same_number);
	const std::size_t other_hash = utility::hash_combine(other_text, other_number);
	const std::size_t other_number_hash = utility::hash_combine(text, other_number);

	ASSERT_EQ(hash, same_hash);
	ASSERT_NE(hash, other_hash);
	ASSERT_NE(hash, other_number_hash);
	ASSERT_NE(other_hash, other_number_hash);
	ASSERT_NE(hash, std::size_t{ 0 });
	ASSERT_NE(other_hash, std::size_t{ 0 });
}

} // namespace
} // namespace framework_tests
