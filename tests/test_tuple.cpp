#include "janecekvit/utility/tuple.h"

#include <gtest/gtest.h>
#include <string>
#include <tuple>

using namespace janecekvit;

namespace framework_tests
{
class test_tuple : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
	}
};

TEST_F(test_tuple, TestTupleGenerate)
{
	auto callback = [](auto&&... oArgs) -> int
	{
		auto tt = std::forward_as_tuple(oArgs...);
		return static_cast<int>(std::get<0>(tt));
	};
	auto oResultGenerator = utility::tuple::generate<10>(callback);
	ASSERT_EQ(oResultGenerator, std::make_tuple(0, 1, 2, 3, 4, 5, 6, 7, 8, 9));
}

TEST_F(test_tuple, TestTuplePrint)
{
	auto oStream = utility::tuple::print(std::make_tuple(1, 2, 3, "1", "10"), std::string(", "));
	ASSERT_EQ(oStream.str(), std::string("1, 2, 3, 1, 10, "));
}

} // namespace framework_tests
