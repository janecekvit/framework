#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/conversions.h"

#include <gtest/gtest.h>
#include <list>
#include <string>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
class test_conversions : public ::testing::Test
{
};

TEST_F(test_conversions, TestContainerToString)
{
	ASSERT_EQ("a, b, c", utility::conversions::to_string<std::string>(std::vector<std::string>{ "a", "b", "c" }));
	ASSERT_EQ("a", utility::conversions::to_string<std::string>(std::list<std::string>{ "a" }));
	ASSERT_EQ("", utility::conversions::to_string<std::string>(std::vector<std::string>{}));
}

TEST_F(test_conversions, TestUnconvertibleWideStringReturnsEmpty)
{
	ASSERT_EQ("", utility::conversions::to_string(std::wstring(L"\u4e2d")));
}

TEST_F(test_conversions, TestWideContainerToString)
{
	ASSERT_EQ(L"a, b", utility::conversions::to_string<std::wstring>(std::vector<std::wstring>{ L"a", L"b" }));
}

TEST_F(test_conversions, TestConcurrentContainerToString)
{
	auto container = synchronization::concurrent::vector<std::string>();
	container.exclusive()->emplace_back("a");
	container.exclusive()->emplace_back("b");

	ASSERT_EQ("a, b", utility::conversions::to_string<std::string>(container));
}

} // namespace framework_tests
