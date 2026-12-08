#include "janecekvit/utility/finally.h"

#include <gtest/gtest.h>

using namespace janecekvit;

namespace framework_tests
{
class test_finally : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}
	void TearDown() override
	{
	}
};

TEST_F(test_finally, TestFinallyAction)
{
	int result = 0;
	{
		auto finally = utility::final_action([&]()
			{
				result = 5;
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5);
}

TEST_F(test_finally, TestFinallyActionWithException)
{
	int result = 0;
	bool bExceptionThrow = false;
	{
		auto finally = utility::final_action([&]()
			{
				result = 5;
				throw std::runtime_error("HH");
			},
			[&](const std::exception& ex)
			{
				ASSERT_THROW(
					{
						bExceptionThrow = true;
						throw ex;
					},
					std::exception);
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5); // value still on 5
	ASSERT_TRUE(bExceptionThrow);
}

TEST_F(test_finally, TestFinallyMethod)
{
	int result = 0;
	{
		auto finally = utility::make_finally([&]()
			{
				result = 5;
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5);
}

TEST_F(test_finally, TestFinallyMethodWithException)
{
	int result = 0;
	bool bExceptionThrow = false;
	{
		auto finally = utility::make_finally([&]()
			{
				result = 5;
				throw std::runtime_error("HH");
			},
			[&](const std::exception& ex)
			{
				ASSERT_THROW(
					{
						bExceptionThrow = true;
						throw ex;
					},
					std::exception);
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5); // value still on 5
	ASSERT_TRUE(bExceptionThrow);
}

TEST_F(test_finally, TestFinallyNonStdException)
{
	int result = 0;
	{
		auto finally = utility::make_finally([&]()
			{
				result = 5;
				throw 1;
			});
	}

	ASSERT_EQ(result, 5);
}

TEST_F(test_finally, TestFinalActionNamedCallbacks)
{
	int result = 0;
	bool exception_handled = false;
	auto callback = [&]()
	{
		result = 5;
		throw std::runtime_error("HH");
	};
	auto on_exception = [&](const std::exception&)
	{
		exception_handled = true;
	};

	{
		utility::final_action action(callback, on_exception);
	}

	ASSERT_EQ(5, result);
	ASSERT_TRUE(exception_handled);
}

TEST_F(test_finally, TestFinalActionCannotBeDuplicated)
{
	using action_type = utility::final_action<void (*)()>;

	ASSERT_FALSE(std::is_copy_constructible_v<action_type>);
	ASSERT_FALSE(std::is_copy_assignable_v<action_type>);
	ASSERT_FALSE(std::is_move_constructible_v<action_type>);
	ASSERT_FALSE(std::is_move_assignable_v<action_type>);
}

} // namespace framework_tests
