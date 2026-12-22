#include "janecekvit/extensions/extension_method.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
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

inline constexpr extensions::extension_method width_of{ [](rectangle& shape) noexcept -> int&
	{
		return shape.width;
	} };

inline constexpr extensions::extension_method release_value{ [](std::unique_ptr<int> owned)
	{
		return *owned;
	} };

inline constexpr extensions::extension_method_with_arguments is_between{ [](int value, int low, int high) noexcept
	{
		return low <= value && value <= high;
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

struct named_person
{
	std::string name;
};

class test_extension_method : public ::testing::Test
{
};

TEST_F(test_extension_method, applies_to_own_type)
{
	const rectangle shape{ .width = 3, .height = 4 };

	ASSERT_EQ(shape | area, 12);
}

TEST_F(test_extension_method, applies_to_std_type)
{
	const std::string text = "  hello  ";

	ASSERT_EQ(text | trim, "hello");
}

TEST_F(test_extension_method, calls_like_function_object)
{
	ASSERT_EQ(twice(21), 42);
}

TEST_F(test_extension_method, chains_applications)
{
	ASSERT_EQ("\t hello \n" | trim | to_upper, "HELLO");
}

TEST_F(test_extension_method, composes_extensions)
{
	constexpr auto normalize = trim | to_upper;

	ASSERT_EQ("\t hello \n" | normalize, "HELLO");
}

TEST_F(test_extension_method, composition_applies_first_extension_first)
{
	constexpr auto add_one_then_double = add(1) | twice;

	ASSERT_EQ(3 | add_one_then_double, 8);
}

TEST_F(test_extension_method, pipe_returns_reference_given_by_callable)
{
	rectangle shape{ .width = 3, .height = 4 };

	(shape | width_of) = 7;

	ASSERT_EQ(shape.width, 7);
}

TEST_F(test_extension_method, call_returns_reference_given_by_callable)
{
	rectangle shape{ .width = 3, .height = 4 };

	width_of(shape) = 7;

	ASSERT_EQ(shape.width, 7);
}

TEST_F(test_extension_method, rvalue_subject_is_moved_into_callable)
{
	ASSERT_EQ(std::make_unique<int>(5) | release_value, 5);
}

TEST_F(test_extension_method, conjunction_holds_only_when_both_predicates_hold)
{
	constexpr auto is_even_and_positive = is_even && is_positive;

	ASSERT_TRUE(4 | is_even_and_positive);
	ASSERT_FALSE(-4 | is_even_and_positive);
	ASSERT_FALSE(3 | is_even_and_positive);
	ASSERT_FALSE(-3 | is_even_and_positive);
}

TEST_F(test_extension_method, disjunction_holds_when_either_predicate_holds)
{
	constexpr auto is_even_or_positive = is_even || is_positive;

	ASSERT_TRUE(4 | is_even_or_positive);
	ASSERT_TRUE(-4 | is_even_or_positive);
	ASSERT_TRUE(3 | is_even_or_positive);
	ASSERT_FALSE(-3 | is_even_or_positive);
}

TEST_F(test_extension_method, negation_inverts_predicate)
{
	constexpr auto is_odd = !is_even;

	ASSERT_TRUE(3 | is_odd);
	ASSERT_FALSE(4 | is_odd);
}

TEST_F(test_extension_method, conjunction_skips_second_predicate_when_first_fails)
{
	int evaluated_count = 0;
	const extensions::extension_method counted{ [&evaluated_count](int)
		{
			++evaluated_count;
			return true;
		} };

	static_cast<void>(3 | (is_even && counted));

	ASSERT_EQ(evaluated_count, 0);
}

TEST_F(test_extension_method, disjunction_skips_second_predicate_when_first_holds)
{
	int evaluated_count = 0;
	const extensions::extension_method counted{ [&evaluated_count](int)
		{
			++evaluated_count;
			return true;
		} };

	static_cast<void>(4 | (is_even || counted));

	ASSERT_EQ(evaluated_count, 0);
}

TEST_F(test_extension_method, binds_arguments)
{
	ASSERT_EQ(40 | add(2), 42);
}

TEST_F(test_extension_method, binds_several_arguments_in_given_order)
{
	ASSERT_TRUE(3 | is_between(1, 5));
	ASSERT_FALSE(7 | is_between(1, 5));
}

TEST_F(test_extension_method, bound_arguments_are_copied)
{
	std::string prefix = "he";
	const auto starts_with_he = starts_with(prefix);
	prefix = "xx";
	constexpr std::string_view text = "hello";

	ASSERT_TRUE(text | starts_with_he);
}

TEST_F(test_extension_method, bound_arguments_combine_with_predicates)
{
	const std::vector<std::string> words{ "alpha", "beta", "alphabet", "gamma" };

	const auto count = std::ranges::count_if(words, starts_with("alpha") || starts_with("g"));

	ASSERT_EQ(count, 3);
}

TEST_F(test_extension_method, usable_as_ranges_predicate)
{
	const std::vector<int> values{ -4, -1, 2, 3, 4, 6 };

	const auto count = std::ranges::count_if(values, is_even && is_positive);

	ASSERT_EQ(count, 3);
}

TEST_F(test_extension_method, applies_to_ranges_pipeline)
{
	const std::vector<int> values{ 1, 2, 3, 4, 6 };

	const auto total = values | std::views::filter(is_even) | sum;

	ASSERT_EQ(total, 12);
}

TEST_F(test_extension_method, evaluates_at_compile_time)
{
	static_assert((21 | twice) == 42);
	static_assert((21 | (twice | twice)) == 84);
	static_assert((40 | add(2)) == 42);
	static_assert(4 | (is_even && is_positive));
	static_assert(!(3 | (is_even && is_positive)));
	static_assert(("  abc  " | trim) == "abc");
}

TEST_F(test_extension_method, rejects_non_matching_subject)
{
	static_assert(applicable_to<int, decltype(is_even)>);
	static_assert(!applicable_to<std::string, decltype(is_even)>);
	static_assert(!applicable_to<int, decltype(trim)>);
	static_assert(!applicable_to<int, decltype(sum)>);
	static_assert(!applicable_to<int, decltype(is_even && trim)>);
	static_assert(!applicable_to<int, decltype(add)>);
}

TEST_F(test_extension_method, combines_only_extensions)
{
	static_assert(and_combinable<decltype(is_even), decltype(is_positive)>);
	static_assert(!and_combinable<decltype(is_even), bool>);
	static_assert(!and_combinable<bool, decltype(is_even)>);
	static_assert(!applicable_without_parentheses<int, decltype(is_even), decltype(is_positive)>);
}

TEST_F(test_extension_method, stateless_extension_is_empty)
{
	static_assert(std::is_empty_v<decltype(is_even)>);
	static_assert(sizeof(is_even) == 1);
	static_assert(std::is_empty_v<decltype(add)>);
	static_assert(sizeof(add) == 1);
}

TEST_F(test_extension_method, propagates_noexcept)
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

TEST_F(test_extension_method, composition_owns_what_refers_into_result_of_first_step)
{
	constexpr extensions::extension_method load_person([](int length)
		{
			return named_person{ std::string(static_cast<std::size_t>(length), 'x') };
		});
	constexpr extensions::extension_method name_of([](const named_person& person) -> const std::string&
		{
			return person.name;
		});
	constexpr auto loaded_name = load_person | name_of;

	const auto& name = 64 | loaded_name;

	static_assert(std::is_same_v<decltype(64 | loaded_name), std::string>);
	ASSERT_EQ(name, std::string(64, 'x'));
}

TEST_F(test_extension_method, composition_keeps_reference_that_does_not_depend_on_temporary)
{
	constexpr extensions::extension_method itself([](named_person& person) -> named_person&
		{
			return person;
		});
	constexpr extensions::extension_method name_of([](named_person& person) -> std::string&
		{
			return person.name;
		});
	named_person person{ "old" };

	person | (itself | name_of) = "new";

	ASSERT_EQ(person.name, "new");
}

TEST_F(test_extension_method, composition_refuses_subject_its_first_extension_does_not_accept)
{
	static_assert(applicable_to<int, decltype(twice | is_even)>);
	static_assert(!applicable_to<std::string, decltype(twice | is_even)>);
}

TEST_F(test_extension_method, composition_transforms_elements_of_range)
{
	const std::vector<rectangle> shapes{
		{ 2, 3 },
		{ 1, 3 }
	};
	std::vector<bool> even_areas;

	for (const bool even : shapes | std::views::transform(area | is_even))
		even_areas.emplace_back(even);

	ASSERT_EQ(even_areas, (std::vector<bool>{ true, false }));
}

} // namespace
} // namespace framework_tests
