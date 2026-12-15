#include "janecekvit/utility/finally.h"

#include <exception>
#include <gtest/gtest.h>
#include <stdexcept>
#include <type_traits>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
class test_finally : public ::testing::Test
{
};

TEST_F(test_finally, finally_action)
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

TEST_F(test_finally, finally_action_with_exception)
{
	int result = 0;
	bool exception_thrown = false;
	{
		auto finally = utility::final_action([&]()
			{
				result = 5;
				throw std::runtime_error("HH");
			},
			[&](const std::exception& error)
			{
				ASSERT_THROW(
					{
						exception_thrown = true;
						throw error;
					},
					std::exception);
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5);
	ASSERT_TRUE(exception_thrown);
}

TEST_F(test_finally, finally_method)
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

TEST_F(test_finally, finally_method_with_exception)
{
	int result = 0;
	bool exception_thrown = false;
	{
		auto finally = utility::make_finally([&]()
			{
				result = 5;
				throw std::runtime_error("HH");
			},
			[&](const std::exception& error)
			{
				ASSERT_THROW(
					{
						exception_thrown = true;
						throw error;
					},
					std::exception);
			});

		ASSERT_EQ(result, 0);
	}

	ASSERT_EQ(result, 5);
	ASSERT_TRUE(exception_thrown);
}

TEST_F(test_finally, finally_non_std_exception)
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

TEST_F(test_finally, final_action_named_callbacks)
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

TEST_F(test_finally, final_action_cannot_be_duplicated)
{
	using action_type = utility::final_action<void (*)()>;

	ASSERT_FALSE(std::is_copy_constructible_v<action_type>);
	ASSERT_FALSE(std::is_copy_assignable_v<action_type>);
	ASSERT_FALSE(std::is_move_constructible_v<action_type>);
	ASSERT_FALSE(std::is_move_assignable_v<action_type>);
}

} // namespace
} // namespace framework_tests
