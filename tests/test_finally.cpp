#include "janecekvit/utility/finally.h"
#include "janecekvit/utility/lazy.h"

#include <exception>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct lvalue_only_callback
{
	void operator()() &
	{
	}

	void operator()(const std::exception&) &
	{
	}
};

struct rvalue_only_callback
{
	void operator()() &&
	{
	}

	void operator()(const std::exception&) &&
	{
	}
};

template <class... _Callbacks>
concept can_make_finally = requires(_Callbacks&&... callbacks) { utility::make_finally(std::forward<_Callbacks>(callbacks)...); };

class test_finally : public ::testing::Test
{
};

TEST_F(test_finally, callback_runs_at_scope_exit_and_not_before)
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

TEST_F(test_finally, exception_from_callback_reaches_exception_callback)
{
	std::string handled_message;
	{
		auto finally = utility::make_finally([]()
			{
				throw std::runtime_error("HH");
			},
			[&](const std::exception& error)
			{
				handled_message = error.what();
			});
	}

	ASSERT_EQ(handled_message, "HH");
}

TEST_F(test_finally, exception_that_is_not_std_exception_is_swallowed)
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

TEST_F(test_finally, callback_may_change_its_own_state)
{
	int result = 0;
	{
		auto finally = utility::make_finally([&result, calls = 0]() mutable
			{
				result = ++calls;
			});
	}

	ASSERT_EQ(result, 1);
}

TEST_F(test_finally, exception_callback_may_change_its_own_state)
{
	int handled = 0;
	{
		auto finally = utility::make_finally([]()
			{
				throw std::runtime_error("HH");
			},
			[&handled, calls = 0](const std::exception&) mutable
			{
				handled = ++calls;
			});
	}

	ASSERT_EQ(handled, 1);
}

TEST_F(test_finally, exception_from_exception_callback_is_swallowed)
{
	bool reported = false;
	{
		auto finally = utility::make_finally([]()
			{
				throw std::runtime_error("HH");
			},
			[&reported](const std::exception&)
			{
				reported = true;
				throw std::runtime_error("report failed");
			});
	}

	ASSERT_TRUE(reported);
}

TEST_F(test_finally, final_action_takes_lvalue_callbacks)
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

TEST_F(test_finally, final_action_can_be_neither_copied_nor_moved)
{
	using action_type = utility::final_action<void (*)()>;

	ASSERT_FALSE(std::is_copy_constructible_v<action_type>);
	ASSERT_FALSE(std::is_copy_assignable_v<action_type>);
	ASSERT_FALSE(std::is_move_constructible_v<action_type>);
	ASSERT_FALSE(std::is_move_assignable_v<action_type>);
}

TEST_F(test_finally, callback_needs_only_call_through_lvalue)
{
	static_assert(can_make_finally<lvalue_only_callback>);
	static_assert(!can_make_finally<rvalue_only_callback>);
	static_assert(can_make_finally<lvalue_only_callback, lvalue_only_callback>);
	static_assert(!can_make_finally<lvalue_only_callback, rvalue_only_callback>);
}

TEST_F(test_finally, callback_with_result_that_must_be_used_is_called)
{
	int closed = 0;
	const auto close = [&closed](int value)
	{
		return closed = value;
	};
	{
		const auto cleanup = utility::make_finally(utility::make_lazy(close, 5));
	}

	ASSERT_EQ(closed, 5);
}

} // namespace
} // namespace framework_tests
