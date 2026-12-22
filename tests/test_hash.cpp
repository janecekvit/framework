#include "janecekvit/utility/hash.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <string>

using namespace janecekvit;

namespace consumer
{
struct key
{
	int value = 0;
};

template <class _T, class... _Args>
std::size_t hash_combine(const _T&, const _Args&...);
} // namespace consumer

template <>
struct std::hash<consumer::key>
{
	std::size_t operator()(const consumer::key& hashed) const noexcept
	{
		return std::hash<int>{}(hashed.value);
	}
};

namespace framework_tests
{
namespace
{
struct fixed_hash
{
	std::size_t value = 0;
};
} // namespace
} // namespace framework_tests

template <>
struct std::hash<framework_tests::fixed_hash>
{
	std::size_t operator()(const framework_tests::fixed_hash& hashed) const noexcept
	{
		return hashed.value;
	}
};

namespace framework_tests
{
namespace
{
class test_hash : public ::testing::Test
{
};

TEST_F(test_hash, equal_arguments_give_equal_hash)
{
	const std::size_t hash = utility::hash_combine(std::string("ano"), 5);
	const std::size_t same_hash = utility::hash_combine(std::string("ano"), 5);

	ASSERT_EQ(hash, same_hash);
}

TEST_F(test_hash, each_argument_changes_hash)
{
	const std::size_t hash = utility::hash_combine(fixed_hash{ 1 }, fixed_hash{ 12 });
	const std::size_t other_first_hash = utility::hash_combine(fixed_hash{ 2 }, fixed_hash{ 12 });
	const std::size_t other_second_hash = utility::hash_combine(fixed_hash{ 1 }, fixed_hash{ 13 });

	ASSERT_NE(hash, other_first_hash);
	ASSERT_NE(hash, other_second_hash);
}

TEST_F(test_hash, order_of_arguments_changes_hash)
{
	const std::size_t hash = utility::hash_combine(fixed_hash{ 1 }, fixed_hash{ 12 });
	const std::size_t swapped_hash = utility::hash_combine(fixed_hash{ 12 }, fixed_hash{ 1 });

	ASSERT_NE(hash, swapped_hash);
}

TEST_F(test_hash, single_argument_gives_its_std_hash)
{
	ASSERT_EQ(utility::hash_combine(fixed_hash{ 7 }), std::size_t{ 7 });
}

TEST_F(test_hash, arguments_mix_with_golden_ratio_as_wide_as_size_t)
{
	const std::size_t expected = sizeof(std::size_t) == 8 ? static_cast<std::size_t>(0x9e3779b97f4a7f15ULL) : std::size_t{ 0x9e377cb1 };

	ASSERT_EQ(utility::hash_combine(fixed_hash{ 1 }, fixed_hash{ 12 }), expected);
}

TEST_F(test_hash, function_of_same_name_beside_argument_type_is_not_called)
{
	ASSERT_EQ(utility::hash_combine(1, consumer::key{ 2 }, 3), utility::hash_combine(1, 2, 3));
}

} // namespace
} // namespace framework_tests
