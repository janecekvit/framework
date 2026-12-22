#include "janecekvit/utility/container.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
template <class _Container, class _Key, class _Func>
concept can_execute = requires(_Container& container, const _Key& key, const _Func& callback) { utility::try_execute_on_container(container, key, callback); };

class test_container : public ::testing::Test
{
};

TEST_F(test_container, execute_returns_callback_result_or_default_for_missing_key)
{
	std::unordered_map<std::size_t, std::string> words = {
		{ 5, "tezko" }
	};
	auto found_result = utility::execute_on_container(words, 5, [](std::string&)
		{
			return 20;
		});

	auto missing_result = utility::execute_on_container(words, 6, [](std::string&)
		{
			return 10;
		});

	ASSERT_EQ(found_result, 20);
	ASSERT_EQ(missing_result, 0);
}

TEST_F(test_container, execute_passes_const_element_of_const_container)
{
	const std::unordered_map<std::size_t, std::string> words = {
		{ 5, "tezko" }
	};
	auto found_result = utility::execute_on_container(words, 5, [](const std::string&)
		{
			return 20;
		});

	auto missing_result = utility::execute_on_container(words, 6, [](const std::string&)
		{
			return 10;
		});

	ASSERT_EQ(found_result, 20);
	ASSERT_EQ(missing_result, 0);
}

TEST_F(test_container, execute_passes_whole_element_of_set_of_pairs)
{
	const std::set<std::pair<int, int>> points = {
		{ 1, 2 }
	};

	const auto found = utility::execute_on_container(points, std::pair{ 1, 2 }, [](const std::pair<int, int>& point)
		{
			return point.first + point.second;
		});

	ASSERT_EQ(found, 3);
}

TEST_F(test_container, execute_returns_copy_of_what_callback_refers_to)
{
	std::unordered_map<std::size_t, std::string> words = {
		{ 5, "tezko" }
	};
	auto refer = [](std::string& word) -> std::string&
	{
		return word;
	};

	const auto found = utility::execute_on_container(words, 5, refer);
	const auto missing = utility::execute_on_container(words, 6, refer);

	ASSERT_EQ(found, "tezko");
	ASSERT_EQ(missing, "");
}

TEST_F(test_container, execute_finds_character_in_string)
{
	std::string text = "abc";
	const char found = utility::execute_on_container(text, 'b', [](char& character)
		{
			return character;
		});

	ASSERT_EQ('b', found);
}

TEST_F(test_container, try_execute_tells_missing_key_from_default_result)
{
	std::unordered_map<std::size_t, int> values = {
		{ 5, 0 },
		{ 7, 3 }
	};
	auto read = [](const int& value)
	{
		return value;
	};

	const auto found_result = utility::try_execute_on_container(values, 5, read);
	const auto other_found_result = utility::try_execute_on_container(values, 7, read);
	const auto missing_result = utility::try_execute_on_container(values, 6, read);

	ASSERT_EQ(found_result, std::optional<int>(0));
	ASSERT_EQ(other_found_result, std::optional<int>(3));
	ASSERT_EQ(missing_result, std::optional<int>());
}

TEST_F(test_container, try_execute_with_void_callback_tells_whether_key_was_found)
{
	std::vector<int> values = { 1, 2, 3 };
	int visited = 0;
	auto visit = [&visited](int& value)
	{
		visited = value;
	};

	const bool found = utility::try_execute_on_container(values, 2, visit);
	const bool missing = utility::try_execute_on_container(values, 7, visit);

	ASSERT_TRUE(found);
	ASSERT_FALSE(missing);
	ASSERT_EQ(visited, 2);
}

TEST_F(test_container, try_execute_rejects_what_it_cannot_search_or_return)
{
	const auto same = [](auto&& value) -> decltype(auto)
	{
		return std::forward<decltype(value)>(value);
	};
	const auto number = [](const auto&)
	{
		return 1;
	};
	const auto is_small = [](int value)
	{
		return value < 5;
	};
	const auto uncommon = std::views::iota(0, 10) | std::views::take_while(is_small);

	static_assert(!can_execute<std::unordered_map<int, std::unique_ptr<int>>, int, decltype(same)>);
	static_assert(can_execute<std::unordered_map<int, std::unique_ptr<int>>, int, decltype(number)>);
	static_assert(!can_execute<std::string, std::string, decltype(number)>);
	static_assert(!can_execute<decltype(uncommon), int, decltype(number)>);
}

} // namespace
} // namespace framework_tests
