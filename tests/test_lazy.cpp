#include "janecekvit/utility/lazy.h"

#include <gtest/gtest.h>
#include <type_traits>
#include <utility>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
class counter
{
public:
	int increment()
	{
		return ++_value;
	}

private:
	int _value = 0;
};

class test_lazy : public ::testing::Test
{
};

TEST_F(test_lazy, action_runs_only_when_called)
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

TEST_F(test_lazy, call_returns_result_of_callable)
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

TEST_F(test_lazy, call_passes_stored_arguments)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::make_lazy(std::move(add), 5, 6);
	ASSERT_EQ(action(), 11);
}

TEST_F(test_lazy, stored_arguments_cannot_be_replaced_at_call)
{
	auto add = [](int left, int right)
	{
		return left + right;
	};
	auto action = utility::make_lazy(std::move(add), 5, 6);

	const bool call_takes_arguments = std::is_invocable_v<decltype(action)&, int, int>;
	const bool const_call_takes_arguments = std::is_invocable_v<const decltype(action)&, int, int>;

	ASSERT_FALSE(call_takes_arguments);
	ASSERT_FALSE(const_call_takes_arguments);
}

TEST_F(test_lazy, lvalue_arguments_are_copied_when_stored)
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

TEST_F(test_lazy, constructor_deduces_stored_types_like_make_lazy)
{
	int second = 6;
	utility::lazy_action action([](int left, int right)
		{
			return left + right;
		},
		5, second);

	second = 10;
	ASSERT_EQ(action(), 15);
}

TEST_F(test_lazy, mutable_callable_keeps_its_state_between_calls)
{
	auto action = utility::make_lazy([calls = 0]() mutable
		{
			return ++calls;
		});

	std::ignore = action();
	ASSERT_EQ(action(), 2);
}

TEST_F(test_lazy, member_function_calls_stored_object)
{
	counter calls;
	auto action = utility::make_lazy(&counter::increment, calls);

	std::ignore = calls.increment();
	ASSERT_EQ(action(), 2);
}

TEST_F(test_lazy, stateless_action_holds_no_type_erased_callable)
{
	auto action = utility::make_lazy([]()
		{
			return 1;
		});

	ASSERT_TRUE(std::is_trivially_destructible_v<decltype(action)>);
}

} // namespace
} // namespace framework_tests
