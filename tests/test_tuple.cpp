#include "janecekvit/utility/tuple.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <tuple>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
class test_tuple : public ::testing::Test
{
};

TEST_F(test_tuple, generate_calls_callback_with_each_index_in_order)
{
	auto index_to_int = [](std::size_t index)
	{
		return static_cast<int>(index);
	};
	auto generated = utility::tuple::generate<10>(index_to_int);
	ASSERT_EQ(generated, std::make_tuple(0, 1, 2, 3, 4, 5, 6, 7, 8, 9));
}

TEST_F(test_tuple, generate_takes_more_elements_than_char_counts)
{
	auto generated = utility::tuple::generate<128>([](std::size_t index)
		{
			return index;
		});

	ASSERT_EQ(std::tuple_size_v<decltype(generated)>, std::size_t{ 128 });
	ASSERT_EQ(std::get<127>(generated), std::size_t{ 127 });
}

TEST_F(test_tuple, generate_of_no_element_gives_empty_tuple)
{
	const auto generated = utility::tuple::generate<0>([](std::size_t index)
		{
			return index;
		});

	ASSERT_EQ(std::tuple_size_v<decltype(generated)>, std::size_t{ 0 });
}

TEST_F(test_tuple, print_writes_each_element_followed_by_delimiter)
{
	auto stream = utility::tuple::print(std::make_tuple(1, 2, 3, "1", "10"), std::string(", "));
	ASSERT_EQ(stream.str(), std::string("1, 2, 3, 1, 10, "));
}

TEST_F(test_tuple, generate_calls_generator_in_order_without_copying_it)
{
	const auto numbers = utility::tuple::generate<3>([next = std::make_unique<int>(5)](std::size_t) mutable
		{
			return (*next)++;
		});

	ASSERT_EQ(numbers, std::make_tuple(5, 6, 7));
}

} // namespace
} // namespace framework_tests
