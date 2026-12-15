#include "janecekvit/constraints/constraints.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
class test_constraints : public ::testing::Test
{
};

TEST_F(test_constraints, container_traits_stl)
{
	using int_string_map = std::map<int, std::string>;
	using string_int_map = std::unordered_map<std::string, int>;

	ASSERT_TRUE(constraints::is_container_v<std::vector<int>>);
	ASSERT_TRUE(constraints::is_container_v<std::list<int>>);
	ASSERT_TRUE(constraints::is_container_v<std::set<std::string>>);
	ASSERT_TRUE(constraints::is_container_v<int_string_map>);
	ASSERT_TRUE(constraints::is_container_v<std::unordered_set<int>>);
	ASSERT_TRUE(constraints::is_container_v<string_int_map>);
}

TEST_F(test_constraints, container_traits)
{
	struct without_end
	{
		int* begin()
		{
			return nullptr;
		}

		std::size_t size()
		{
			return 0;
		}
	};

	struct without_begin
	{
		int* end()
		{
			return nullptr;
		}

		std::size_t size()
		{
			return 0;
		}
	};

	struct without_size
	{
		int* begin()
		{
			return nullptr;
		}

		int* end()
		{
			return nullptr;
		}
	};

	struct custom_container
	{
		int* begin()
		{
			return nullptr;
		}

		int* end()
		{
			return nullptr;
		}

		std::size_t size()
		{
			return 0;
		}
	};

	ASSERT_FALSE(constraints::is_container_v<int>);
	ASSERT_TRUE(constraints::is_container_v<std::string>);
	ASSERT_FALSE(constraints::is_container_v<without_end>);
	ASSERT_FALSE(constraints::is_container_v<without_begin>);
	ASSERT_FALSE(constraints::is_container_v<without_size>);
	ASSERT_TRUE(constraints::is_container_v<custom_container>);
}

TEST_F(test_constraints, traits_edge_cases)
{
	struct int_deleter
	{
		void operator()(int* value) const
		{
			delete value;
		}
	};

	static_assert(constraints::is_unique_ptr_v<std::unique_ptr<int, int_deleter>>);
	static_assert(constraints::is_iterator_v<std::back_insert_iterator<std::vector<int>>>);
	static_assert(constraints::is_iterator_v<std::vector<int>::iterator>);
	static_assert(!constraints::is_iterator_v<int>);
	static_assert(!constraints::is_foundable_v<std::string, char>);
	static_assert(constraints::is_foundable_v<std::map<int, int>, int>);
}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
TEST_F(test_constraints, has_formatter_tells_enabled_formatter_from_disabled_one)
{
	struct without_formatter
	{
	};

	const bool formats_int = constraints::has_formatter<const int&, char>;
	const bool formats_plain_struct = constraints::has_formatter<without_formatter, char>;
	const bool formats_narrow_text_as_wide = constraints::has_formatter<std::string, wchar_t>;

	ASSERT_TRUE(formats_int);
	ASSERT_FALSE(formats_plain_struct);
	ASSERT_FALSE(formats_narrow_text_as_wide);
}
#endif

} // namespace
} // namespace framework_tests
