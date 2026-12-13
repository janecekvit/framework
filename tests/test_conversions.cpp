#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/conversions.h"

#include <gtest/gtest.h>
#include <list>
#include <string>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct to_utf8_case
{
	std::wstring wide;
	std::string utf8;
};

const to_utf8_case to_utf8_cases[] = {
	{ L"", "" },
	{ L"plain", "plain" },
	{ L"\u0159", "\xC5\x99" },
	{ L"\u4e2d", "\xE4\xB8\xAD" },
	{ L"\U0001F600", "\xF0\x9F\x98\x80" },
	{ std::wstring(L"a\0b", 3), std::string("a\0b", 3) },
	{ std::wstring{ static_cast<wchar_t>(0xD83D), L'x' }, "\xEF\xBF\xBDx" },
	{ std::wstring{ L'x', static_cast<wchar_t>(0xD83D) }, "x\xEF\xBF\xBD" },
	{ std::wstring{ static_cast<wchar_t>(0xDE00) }, "\xEF\xBF\xBD" },
};
} // namespace

class test_conversions : public ::testing::Test
{
};

class test_conversions_to_utf8 : public ::testing::TestWithParam<to_utf8_case>
{
};

TEST_P(test_conversions_to_utf8, EncodesWideText)
{
	ASSERT_EQ(GetParam().utf8, utility::conversions::to_utf8(GetParam().wide));
}

INSTANTIATE_TEST_SUITE_P(CodePoints, test_conversions_to_utf8, ::testing::ValuesIn(to_utf8_cases));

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
