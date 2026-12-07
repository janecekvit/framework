#include "janecekvit/extensions/extension_method.h"

#include <algorithm>
#include <cctype>
#include <gtest/gtest.h>
#include <numeric>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct rectangle
{
	int width = 0;
	int height = 0;
};

inline constexpr extensions::extension_method area{ [](const rectangle& shape) noexcept
	{
		return shape.width * shape.height;
	} };

inline constexpr extensions::extension_method is_even{ [](int value) noexcept
	{
		return value % 2 == 0;
	} };

inline constexpr extensions::extension_method is_positive{ [](int value) noexcept
	{
		return value > 0;
	} };

inline constexpr extensions::extension_method twice{ [](int value) noexcept
	{
		return value * 2;
	} };

inline constexpr extensions::extension_method trim{ [](std::string_view text) noexcept
	{
		constexpr std::string_view whitespace = " \t\r\n";
		const auto first = text.find_first_not_of(whitespace);
		if (first == std::string_view::npos)
			return std::string_view{};

		return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
	} };

inline constexpr extensions::extension_method to_upper{ [](std::string_view text)
	{
		std::string result(text);
		std::ranges::transform(result, result.begin(), [](unsigned char character)
			{
				return static_cast<char>(std::toupper(character));
			});
		return result;
	} };

inline constexpr extensions::extension_method parse_int{ [](const std::string& text)
	{
		return std::stoi(text);
	} };

inline constexpr extensions::extension_method sum{ []<std::ranges::input_range _Range>(_Range&& range)
	{
		return std::accumulate(std::ranges::begin(range), std::ranges::end(range), std::ranges::range_value_t<_Range>{});
	} };

inline constexpr extensions::extension_method_with_arguments add{ [](int value, int addend) noexcept
	{
		return value + addend;
	} };

inline constexpr extensions::extension_method_with_arguments starts_with{ [](std::string_view text, std::string_view prefix) noexcept
	{
		return text.starts_with(prefix);
	} };

template <class _Subject, class _Extension>
concept applicable_to = requires(_Subject&& subject, const _Extension& extension) {
	std::forward<_Subject>(subject) | extension;
};

template <class _Left, class _Right>
concept and_combinable = requires(const _Left& left, const _Right& right) {
	left && right;
};

template <class _Subject, class _First, class _Second>
concept applicable_without_parentheses = requires(const _Subject& subject, const _First& first, const _Second& second) {
	subject | first && second;
};
} // namespace

class test_extension_method : public ::testing::Test
{
};

TEST_F(test_extension_method, TestAppliesToOwnType)
{
	const rectangle shape{ .width = 3, .height = 4 };

	ASSERT_EQ(shape | area, 12);
}

TEST_F(test_extension_method, TestAppliesToStdType)
{
	const std::string text = "  hello  ";

	ASSERT_EQ(text | trim, "hello");
}

TEST_F(test_extension_method, TestCallsLikeFunctionObject)
{
	ASSERT_EQ(twice(21), 42);
}

TEST_F(test_extension_method, TestChainsApplications)
{
	ASSERT_EQ("\t hello \n" | trim | to_upper, "HELLO");
}

TEST_F(test_extension_method, TestComposesExtensions)
{
	constexpr auto normalize = trim | to_upper;

	ASSERT_EQ("\t hello \n" | normalize, "HELLO");
}

TEST_F(test_extension_method, TestBuildsPredicates)
{
	constexpr auto is_even_and_positive = is_even && is_positive;
	constexpr auto is_odd_or_negative = !is_even || !is_positive;

	ASSERT_TRUE(4 | is_even_and_positive);
	ASSERT_FALSE(-4 | is_even_and_positive);
	ASSERT_FALSE(3 | is_even_and_positive);
	ASSERT_TRUE(3 | is_odd_or_negative);
	ASSERT_TRUE(-4 | is_odd_or_negative);
	ASSERT_FALSE(4 | is_odd_or_negative);
}

TEST_F(test_extension_method, TestPredicatesShortCircuit)
{
	int evaluated_count = 0;
	const extensions::extension_method counted{ [&evaluated_count](int)
		{
			++evaluated_count;
			return true;
		} };

	static_cast<void>(3 | (is_even && counted));
	static_cast<void>(4 | (is_even || counted));

	ASSERT_EQ(evaluated_count, 0);
}

TEST_F(test_extension_method, TestBindsArguments)
{
	ASSERT_EQ(40 | add(2), 42);
}

TEST_F(test_extension_method, TestBoundArgumentsAreCopied)
{
	std::string prefix = "he";
	const auto starts_with_he = starts_with(prefix);
	prefix = "xx";
	constexpr std::string_view text = "hello";

	ASSERT_TRUE(text | starts_with_he);
}

TEST_F(test_extension_method, TestBoundArgumentsCombineWithPredicates)
{
	const std::vector<std::string> words{ "alpha", "beta", "alphabet", "gamma" };

	const auto count = std::ranges::count_if(words, starts_with("alpha") || starts_with("g"));

	ASSERT_EQ(count, 3);
}

TEST_F(test_extension_method, TestUsableAsRangesPredicate)
{
	const std::vector<int> values{ -4, -1, 2, 3, 4, 6 };

	const auto count = std::ranges::count_if(values, is_even && is_positive);

	ASSERT_EQ(count, 3);
}

TEST_F(test_extension_method, TestAppliesToRangesPipeline)
{
	const std::vector<int> values{ 1, 2, 3, 4, 6 };

	const auto total = values | std::views::filter(is_even) | sum;

	ASSERT_EQ(total, 12);
}

TEST_F(test_extension_method, TestEvaluatesAtCompileTime)
{
	static_assert((21 | twice) == 42);
	static_assert((21 | (twice | twice)) == 84);
	static_assert((40 | add(2)) == 42);
	static_assert(4 | (is_even && is_positive));
	static_assert(!(3 | (is_even && is_positive)));
	static_assert(("  abc  " | trim) == "abc");
}

TEST_F(test_extension_method, TestRejectsNonMatchingSubject)
{
	static_assert(applicable_to<int, decltype(is_even)>);
	static_assert(!applicable_to<std::string, decltype(is_even)>);
	static_assert(!applicable_to<int, decltype(trim)>);
	static_assert(!applicable_to<int, decltype(sum)>);
	static_assert(!applicable_to<int, decltype(is_even && trim)>);
	static_assert(!applicable_to<int, decltype(add)>);
}

TEST_F(test_extension_method, TestCombinesOnlyExtensions)
{
	static_assert(and_combinable<decltype(is_even), decltype(is_positive)>);
	static_assert(!and_combinable<decltype(is_even), bool>);
	static_assert(!and_combinable<bool, decltype(is_even)>);
	static_assert(!applicable_without_parentheses<int, decltype(is_even), decltype(is_positive)>);
}

TEST_F(test_extension_method, TestStatelessExtensionIsEmpty)
{
	static_assert(std::is_empty_v<decltype(is_even)>);
	static_assert(sizeof(is_even) == 1);
	static_assert(std::is_empty_v<decltype(add)>);
	static_assert(sizeof(add) == 1);
}

TEST_F(test_extension_method, TestPropagatesNoexcept)
{
	constexpr auto is_even_and_positive = is_even && is_positive;
	constexpr auto is_odd_or_negative = !is_even || !is_positive;
	constexpr auto quadruple = twice | twice;
	constexpr auto add_two = add(2);
	constexpr auto parse_twice = parse_int | twice;

	static_assert(noexcept(4 | is_even));
	static_assert(noexcept(4 | is_even_and_positive));
	static_assert(noexcept(4 | is_odd_or_negative));
	static_assert(noexcept(4 | quadruple));
	static_assert(noexcept(40 | add_two));
	static_assert(!noexcept(std::declval<const std::string&>() | parse_int));
	static_assert(!noexcept(std::declval<const std::string&>() | parse_twice));
}

} // namespace framework_tests
