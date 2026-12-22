#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/conversions.h"

#include <gtest/gtest.h>
#include <list>
#include <string>
#include <string_view>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct text_case
{
	std::wstring wide;
	std::string utf8;
};

const text_case valid_text_cases[] = {
	{ L"", "" },
	{ L"plain", "plain" },
	{ L"\u007f\u0080", "\x7F\xC2\x80" },
	{ L"\u0159", "\xC5\x99" },
	{ L"\u07ff\u0800", "\xDF\xBF\xE0\xA0\x80" },
	{ L"\u4e2d", "\xE4\xB8\xAD" },
	{ L"\ud7ff\ue000", "\xED\x9F\xBF\xEE\x80\x80" },
	{ L"\uffff", "\xEF\xBF\xBF" },
	{ L"\U00010000", "\xF0\x90\x80\x80" },
	{ L"\U0001F600", "\xF0\x9F\x98\x80" },
	{ L"\U0010FFFF", "\xF4\x8F\xBF\xBF" },
	{ std::wstring(L"a\0b", 3), std::string("a\0b", 3) },
};

const text_case malformed_wide_cases[] = {
	{ std::wstring{ static_cast<wchar_t>(0xD83D), L'x' }, "\xEF\xBF\xBDx" },
	{ std::wstring{ L'x', static_cast<wchar_t>(0xD83D) }, "x\xEF\xBF\xBD" },
	{ std::wstring{ static_cast<wchar_t>(0xDE00) },		"\xEF\xBF\xBD"  },
	{ std::wstring{ static_cast<wchar_t>(0xD800) },		"\xEF\xBF\xBD"  },
	{ std::wstring{ static_cast<wchar_t>(0xDFFF) },		"\xEF\xBF\xBD"  },
};

const text_case malformed_utf8_cases[] = {
	{ L"\ufffd",				   "\x80"				},
	{ L"\ufffd",				   "\xC5"				},
	{ L"\ufffdx",				  "\xC5x"			  },
	{ L"\ufffd",				   "\xE4\xB8"			},
	{ L"\ufffdx",				  "\xF0\x9F\x98x"	  },
	{ L"\ufffd\ufffd",			   "\xC0\xAF"		  },
	{ L"\ufffd\ufffd\ufffd",		 "\xE0\x80\xAF"		},
	{ L"\ufffd\ufffd\ufffd",		 "\xED\xA0\x80"		},
	{ L"\ufffd\ufffd\ufffd\ufffd", "\xF4\x90\x80\x80" },
	{ L"\ufffd",				   "\xF5"				},
	{ L"\ufffd",				   "\xFF"				},
	{ L"p\ufffd\ufffdli\ufffd",	"p\xF8\xEDli\x9A"  },
};

template <class _Container>
concept joined_to_string = requires(const _Container& container) { utility::conversions::to_string<std::string>(container); };

template <class _Container>
concept joins = requires(const _Container& container) { utility::conversions::to_string<std::string>(container); };

class test_conversions : public ::testing::Test
{
};

class test_conversions_valid_text : public ::testing::TestWithParam<text_case>
{
};

class test_conversions_malformed_wide : public ::testing::TestWithParam<text_case>
{
};

class test_conversions_malformed_utf8 : public ::testing::TestWithParam<text_case>
{
};

TEST_P(test_conversions_valid_text, to_string_encodes_utf8)
{
	ASSERT_EQ(GetParam().utf8, utility::conversions::to_string(GetParam().wide));
}

TEST_P(test_conversions_valid_text, to_wstring_decodes_utf8)
{
	ASSERT_EQ(GetParam().wide, utility::conversions::to_wstring(GetParam().utf8));
}

TEST_P(test_conversions_malformed_wide, to_string_replaces_unpaired_surrogate)
{
	ASSERT_EQ(GetParam().utf8, utility::conversions::to_string(GetParam().wide));
}

TEST_P(test_conversions_malformed_utf8, to_wstring_replaces_malformed_sequence)
{
	ASSERT_EQ(GetParam().wide, utility::conversions::to_wstring(GetParam().utf8));
}

INSTANTIATE_TEST_SUITE_P(code_points, test_conversions_valid_text, ::testing::ValuesIn(valid_text_cases));
INSTANTIATE_TEST_SUITE_P(surrogates, test_conversions_malformed_wide, ::testing::ValuesIn(malformed_wide_cases));
INSTANTIATE_TEST_SUITE_P(sequences, test_conversions_malformed_utf8, ::testing::ValuesIn(malformed_utf8_cases));

TEST_F(test_conversions, to_wstring_reads_nothing_past_end_of_view)
{
	const std::string complete("\xC5\x99");

	ASSERT_EQ(L"\ufffd", utility::conversions::to_wstring(std::string_view(complete).substr(0, 1)));
}

TEST_F(test_conversions, to_string_reads_nothing_past_end_of_view)
{
	const std::wstring complete{ static_cast<wchar_t>(0xD83D), static_cast<wchar_t>(0xDE00) };

	ASSERT_EQ("\xEF\xBF\xBD", utility::conversions::to_string(std::wstring_view(complete).substr(0, 1)));
}

TEST_F(test_conversions, container_to_string)
{
	ASSERT_EQ("a, b, c", utility::conversions::to_string<std::string>(std::vector<std::string>{ "a", "b", "c" }));
	ASSERT_EQ("a", utility::conversions::to_string<std::string>(std::list<std::string>{ "a" }));
	ASSERT_EQ("", utility::conversions::to_string<std::string>(std::vector<std::string>{}));
}

TEST_F(test_conversions, container_to_string_takes_only_items_that_build_string)
{
	static_assert(joined_to_string<std::vector<std::string>>);
	static_assert(joined_to_string<std::vector<const char*>>);
	static_assert(!joined_to_string<std::vector<int>>);
}

TEST_F(test_conversions, unconvertible_wide_string_returns_empty)
{
	ASSERT_EQ("", utility::conversions::to_locale_string(std::wstring(L"\u4e2d")));
}

TEST_F(test_conversions, locale_conversions_keep_ascii)
{
	ASSERT_EQ("plain", utility::conversions::to_locale_string(L"plain"));
	ASSERT_EQ(L"plain", utility::conversions::to_locale_wstring("plain"));
}

TEST_F(test_conversions, wide_container_to_string)
{
	ASSERT_EQ(L"a, b", utility::conversions::to_string<std::wstring>(std::vector<std::wstring>{ L"a", L"b" }));
}

TEST_F(test_conversions, concurrent_container_to_string)
{
	auto container = synchronization::concurrent::vector<std::string>();
	container.exclusive()->emplace_back("a");
	container.exclusive()->emplace_back("b");

	ASSERT_EQ("a, b", utility::conversions::to_string<std::string>(container));
}

TEST_F(test_conversions, locale_conversion_keeps_embedded_zeros)
{
	const std::string narrow("\0ab\0\0cd\0", 8);
	const std::wstring wide(L"\0ab\0\0cd\0", 8);

	ASSERT_EQ(utility::conversions::to_locale_string(wide), narrow);
	ASSERT_EQ(utility::conversions::to_locale_wstring(narrow), wide);
}

TEST_F(test_conversions, concurrent_container_of_other_items_is_not_joined)
{
	static_assert(joins<synchronization::concurrent::vector<std::string>>);
	static_assert(!joins<synchronization::concurrent::vector<int>>);
}

} // namespace
} // namespace framework_tests
