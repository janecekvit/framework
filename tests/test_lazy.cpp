#include "janecekvit/utility/lazy.h"

#include <gtest/gtest.h>
#include <utility>

using namespace janecekvit;

namespace framework_tests
{
class test_lazy : public ::testing::Test
{
};

TEST_F(test_lazy, TestLazyAction)
{
	int result = 0;
	auto action = utility::lazy_action<void>([&]()
		{
			result = 5;
		});

	ASSERT_EQ(result, 0);
	action();
	ASSERT_EQ(result, 5);
}

TEST_F(test_lazy, TestLazyActionReturnValue)
{
	int result = 0;
	auto read_result = [&]()
	{
		return result;
	};
	auto action = utility::lazy_action<int>(std::move(read_result));
	ASSERT_EQ(result, 0);
	result = 5;
	ASSERT_EQ(action(), 5);
}

TEST_F(test_lazy, TestLazyActionParametersDefaultValues)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::lazy_action<int, int, int>(std::move(add), 5, 6);
	ASSERT_EQ(action(), 11);
}

TEST_F(test_lazy, TestLazyActionChangedValuesByParameter)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::lazy_action<int, int, int>(std::move(add), 5, 6);
	ASSERT_EQ(action(5, 9), 14);
}

TEST_F(test_lazy, TestLazyMethod)
{
	int result = 0;
	auto action = utility::make_lazy([&]()
		{
			result = 5;
		});

	ASSERT_EQ(result, 0);
	action();
	ASSERT_EQ(result, 5);
}

TEST_F(test_lazy, TestLazyMethodReturnValue)
{
	int result = 0;
	auto read_result = [&]()
	{
		return result;
	};
	auto action = utility::make_lazy(std::move(read_result));
	ASSERT_EQ(result, 0);
	result = 5;
	ASSERT_EQ(action(), 5);
}

TEST_F(test_lazy, TestLazyMethodParametersDefaultValues)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::make_lazy(std::move(add), 5, 6);
	ASSERT_EQ(action(), 11);
}

TEST_F(test_lazy, TestLazyMethodChangedValuesByParameter)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::make_lazy(std::move(add), 5, 6);
	ASSERT_EQ(action(5, 9), 14);
}

TEST_F(test_lazy, TestLazyLvalueArguments)
{
	int first = 1;
	int second = 2;
	auto action = utility::make_lazy([](int left, int right)
		{
			return left + right;
		},
		first, second);

	second = 10;
	ASSERT_EQ(11, action());
}

} // namespace framework_tests
