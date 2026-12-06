#include "janecekvit/utility/hash.h"

#include <gtest/gtest.h>
#include <string>

using namespace janecekvit;

namespace framework_tests
{
class test_hash : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
	}
};

TEST_F(test_hash, TestHashFunction)
{
	std::string s1("ano");
	std::string s2("ano");
	std::string s3("different");
	int i1 = 5;
	int i2 = 5;
	int i3 = 10;

	size_t hash1 = utility::hash_combine(s1, i1);
	size_t hash2 = utility::hash_combine(s2, i2);
	size_t hash3 = utility::hash_combine(s3, i3);
	size_t hash4 = utility::hash_combine(s1, i3);

	// Same inputs should produce same hash
	ASSERT_EQ(hash1, hash2);

	// Different inputs should produce different hashes (with high probability)
	ASSERT_NE(hash1, hash3);
	ASSERT_NE(hash1, hash4);
	ASSERT_NE(hash3, hash4);

	// Hash should not be zero (basic sanity check)
	ASSERT_NE(hash1, 0);
	ASSERT_NE(hash3, 0);
}

} // namespace framework_tests
