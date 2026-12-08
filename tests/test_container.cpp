#include "janecekvit/utility/container.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <string>
#include <unordered_map>

using namespace janecekvit;

namespace framework_tests
{
class test_container : public ::testing::Test
{
};

TEST_F(test_container, TestExecuteOnContainerObject)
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

TEST_F(test_container, TestExecuteOnContainerObjectConst)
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

TEST_F(test_container, TestExecuteOnString)
{
	std::string text = "abc";
	const char found = utility::execute_on_container(text, 'b', [](char& character)
		{
			return character;
		});

	ASSERT_EQ('b', found);
}

} // namespace framework_tests
