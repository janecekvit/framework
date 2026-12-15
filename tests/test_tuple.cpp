#include "janecekvit/utility/tuple.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <string>
#include <tuple>

using namespace janecekvit;

namespace framework_tests
{
class test_tuple : public ::testing::Test
{
};

TEST_F(test_tuple, TestTupleGenerate)
{
	auto index_to_int = [](std::size_t index)
	{
		return static_cast<int>(index);
	};
	auto generated = utility::tuple::generate<10>(index_to_int);
	ASSERT_EQ(generated, std::make_tuple(0, 1, 2, 3, 4, 5, 6, 7, 8, 9));
}

TEST_F(test_tuple, GenerateTakesMoreElementsThanCharCounts)
{
	auto generated = utility::tuple::generate<128>([](std::size_t index)
		{
			return index;
		});

	ASSERT_EQ(std::tuple_size_v<decltype(generated)>, std::size_t{ 128 });
	ASSERT_EQ(std::get<127>(generated), std::size_t{ 127 });
}

TEST_F(test_tuple, TestTuplePrint)
{
	auto stream = utility::tuple::print(std::make_tuple(1, 2, 3, "1", "10"), std::string(", "));
	ASSERT_EQ(stream.str(), std::string("1, 2, 3, 1, 10, "));
}

} // namespace framework_tests
