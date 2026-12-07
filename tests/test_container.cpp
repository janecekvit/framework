#include "janecekvit/utility/container.h"

#include <gtest/gtest.h>
#include <string>
#include <unordered_map>

using namespace janecekvit;

namespace framework_tests
{
class test_container : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
	}
};

TEST_F(test_container, TestExecuteOnContainerObject)
{
	std::unordered_map<size_t, std::string> myMap = {
		{ 5, "tezko" }
	};
	auto value1 = utility::execute_on_container(myMap, 5, [](std::string&)
		{
			return 20;
		});

	auto value2 = utility::execute_on_container(myMap, 6, [](std::string&)
		{
			return 10;
		});

	ASSERT_EQ(value1, 20);
	ASSERT_EQ(value2, 0);
}

TEST_F(test_container, TestExecuteOnContainerObjectConst)
{
	const std::unordered_map<size_t, std::string> myMap = {
		{ 5, "tezko" }
	};
	auto value1 = utility::execute_on_container(myMap, 5, [](const std::string&)
		{
			return 20;
		});

	auto value2 = utility::execute_on_container(myMap, 6, [](const std::string&)
		{
			return 10;
		});

	ASSERT_EQ(value1, 20);
	ASSERT_EQ(value2, 0);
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
