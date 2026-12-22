#include "janecekvit/constraints/constraints.h"

#include <condition_variable>
#include <cstddef>
#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <semaphore>
#include <set>
#include <shared_mutex>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
struct int_deleter
{
	void operator()(int* value) const
	{
		delete value;
	}
};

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

struct with_both_accessors
{
	int concurrent()
	{
		return 0;
	}

	int exclusive()
	{
		return 0;
	}
};

struct with_concurrent_accessor_only
{
	int concurrent()
	{
		return 0;
	}
};

struct with_exclusive_accessor_only
{
	int exclusive()
	{
		return 0;
	}
};

struct explicit_from_int
{
	explicit explicit_from_int(int)
	{
	}
};

struct implicit_from_int
{
	implicit_from_int(int)
	{
	}
};

struct pointer_like
{
	int& operator*() const
	{
		return *target;
	}

	int* operator->() const
	{
		return target;
	}

	explicit operator bool() const
	{
		return target != nullptr;
	}

	int* target = nullptr;
};

struct without_arrow
{
	int& operator*() const
	{
		return *target;
	}

	explicit operator bool() const
	{
		return target != nullptr;
	}

	int* target = nullptr;
};

struct quiet_condition
{
	void notify_one() noexcept
	{
	}

	void notify_all() noexcept
	{
	}

	void wait(std::unique_lock<std::mutex>&)
	{
	}
};

struct throwing_condition
{
	void notify_one()
	{
	}

	void notify_all() noexcept
	{
	}

	void wait(std::unique_lock<std::mutex>&)
	{
	}
};

class test_constraints : public ::testing::Test
{
};

TEST_F(test_constraints, is_shared_ptr_accepts_shared_pointer_with_any_cv_qualifier)
{
	static_assert(constraints::is_shared_ptr_v<std::shared_ptr<int>>);
	static_assert(constraints::is_shared_ptr_v<const std::shared_ptr<int>>);
	static_assert(constraints::is_shared_ptr_v<volatile std::shared_ptr<int>>);
	static_assert(!constraints::is_shared_ptr_v<std::unique_ptr<int>>);
	static_assert(!constraints::is_shared_ptr_v<std::weak_ptr<int>>);
	static_assert(!constraints::is_shared_ptr_v<int*>);
}

TEST_F(test_constraints, is_weak_ptr_accepts_weak_pointer_with_any_cv_qualifier)
{
	static_assert(constraints::is_weak_ptr_v<std::weak_ptr<int>>);
	static_assert(constraints::is_weak_ptr_v<const std::weak_ptr<int>>);
	static_assert(!constraints::is_weak_ptr_v<std::shared_ptr<int>>);
	static_assert(!constraints::is_weak_ptr_v<int*>);
}

TEST_F(test_constraints, is_unique_ptr_accepts_unique_pointer_with_any_deleter_and_cv_qualifier)
{
	static_assert(constraints::is_unique_ptr_v<std::unique_ptr<int>>);
	static_assert(constraints::is_unique_ptr_v<std::unique_ptr<int, int_deleter>>);
	static_assert(constraints::is_unique_ptr_v<const std::unique_ptr<int>>);
	static_assert(!constraints::is_unique_ptr_v<std::shared_ptr<int>>);
	static_assert(!constraints::is_unique_ptr_v<int*>);
}

TEST_F(test_constraints, is_any_pointer_accepts_raw_shared_and_unique_pointers)
{
	static_assert(constraints::is_any_pointer_v<int*>);
	static_assert(constraints::is_any_pointer_v<std::shared_ptr<int>>);
	static_assert(constraints::is_any_pointer_v<std::unique_ptr<int>>);
	static_assert(!constraints::is_any_pointer_v<std::weak_ptr<int>>);
	static_assert(!constraints::is_any_pointer_v<int>);
}

TEST_F(test_constraints, is_pair_accepts_pair_with_any_cv_qualifier)
{
	static_assert(constraints::is_pair_v<std::pair<int, std::string>>);
	static_assert(constraints::is_pair_v<const std::pair<int, std::string>>);
	static_assert(!constraints::is_pair_v<std::tuple<int, std::string>>);
	static_assert(!constraints::is_pair_v<int>);
}

TEST_F(test_constraints, is_foundable_needs_find_comparable_with_end)
{
	static_assert(constraints::is_foundable_v<std::map<int, int>, int>);
	static_assert(constraints::is_foundable_v<std::set<int>, int>);
	static_assert(!constraints::is_foundable_v<std::vector<int>, int>);
	static_assert(!constraints::is_foundable_v<std::string, char>);
	static_assert(!constraints::is_foundable_v<std::map<int, int>, std::string>);
}

TEST_F(test_constraints, searchable_container_needs_find_or_comparable_elements)
{
	static_assert(constraints::searchable_container<std::map<int, int>, int>);
	static_assert(constraints::searchable_container<const std::vector<int>, int>);
	static_assert(constraints::searchable_container<std::string, char>);
	static_assert(!constraints::searchable_container<std::map<int, int>, std::string>);
	static_assert(!constraints::searchable_container<std::vector<int>, std::string>);
	static_assert(!constraints::searchable_container<int, int>);
}

TEST_F(test_constraints, is_container_accepts_standard_containers)
{
	static_assert(constraints::is_container_v<std::vector<int>>);
	static_assert(constraints::is_container_v<std::list<int>>);
	static_assert(constraints::is_container_v<std::set<std::string>>);
	static_assert(constraints::is_container_v<std::map<int, std::string>>);
	static_assert(constraints::is_container_v<std::unordered_set<int>>);
	static_assert(constraints::is_container_v<std::unordered_map<std::string, int>>);
	static_assert(constraints::is_container_v<std::string>);
	static_assert(constraints::is_container_v<const std::vector<int>>);
}

TEST_F(test_constraints, is_container_needs_begin_end_and_size)
{
	static_assert(constraints::is_container_v<custom_container>);
	static_assert(!constraints::is_container_v<without_begin>);
	static_assert(!constraints::is_container_v<without_end>);
	static_assert(!constraints::is_container_v<without_size>);
	static_assert(!constraints::is_container_v<int>);
}

TEST_F(test_constraints, is_concurrent_container_needs_concurrent_and_exclusive_accessors)
{
	static_assert(constraints::is_concurrent_container_v<with_both_accessors>);
	static_assert(constraints::is_concurrent_container_v<const with_both_accessors>);
	static_assert(!constraints::is_concurrent_container_v<with_concurrent_accessor_only>);
	static_assert(!constraints::is_concurrent_container_v<with_exclusive_accessor_only>);
	static_assert(!constraints::is_concurrent_container_v<std::vector<int>>);
}

TEST_F(test_constraints, is_iterator_accepts_input_and_output_iterators)
{
	static_assert(constraints::is_iterator_v<std::vector<int>::iterator>);
	static_assert(constraints::is_iterator_v<const std::vector<int>::iterator>);
	static_assert(constraints::is_iterator_v<std::back_insert_iterator<std::vector<int>>>);
	static_assert(constraints::is_iterator_v<int*>);
	static_assert(!constraints::is_iterator_v<int>);
	static_assert(!constraints::is_iterator_v<std::vector<int>>);
}

TEST_F(test_constraints, is_tuple_accepts_tuple_with_any_cv_qualifier)
{
	static_assert(constraints::is_tuple_v<std::tuple<int, std::string>>);
	static_assert(constraints::is_tuple_v<std::tuple<>>);
	static_assert(constraints::is_tuple_v<const std::tuple<int, std::string>>);
	static_assert(constraints::is_tuple_v<volatile std::tuple<int>>);
	static_assert(!constraints::is_tuple_v<std::pair<int, std::string>>);
	static_assert(!constraints::is_tuple_v<int>);
}

TEST_F(test_constraints, is_type_in_tuple_finds_exact_element_type)
{
	static_assert(constraints::is_type_in_tuple_v<int, std::tuple<std::string, int>>);
	static_assert(!constraints::is_type_in_tuple_v<long, std::tuple<std::string, int>>);
	static_assert(!constraints::is_type_in_tuple_v<const int, std::tuple<std::string, int>>);
	static_assert(!constraints::is_type_in_tuple_v<int, std::tuple<>>);
}

TEST_F(test_constraints, is_type_in_variant_finds_exact_alternative)
{
	static_assert(constraints::is_type_in_variant_v<int, std::variant<std::string, int>>);
	static_assert(!constraints::is_type_in_variant_v<long, std::variant<std::string, int>>);
	static_assert(!constraints::is_type_in_variant_v<const int, std::variant<std::string, int>>);
}

TEST_F(test_constraints, unify_variant_keeps_each_alternative_once_in_order_of_first_appearance)
{
	using first = std::variant<int, std::string>;
	using second = std::variant<std::string, double, int, char>;
	using unified = constraints::unify_variant_t<first, second>;

	static_assert(std::is_same_v<unified, std::variant<int, std::string, double, char>>);
}

TEST_F(test_constraints, unify_variant_drops_alternative_repeated_in_second_variant)
{
	using unified = constraints::unify_variant_t<std::variant<int>, std::variant<double, double>>;

	static_assert(std::is_same_v<unified, std::variant<int, double>>);
}

TEST_F(test_constraints, is_explicitly_convertible_accepts_explicit_conversion_only)
{
	static_assert(constraints::is_explicitly_convertible_v<int, explicit_from_int>);
	static_assert(!constraints::is_explicitly_convertible_v<int, implicit_from_int>);
	static_assert(!constraints::is_explicitly_convertible_v<std::string, explicit_from_int>);
}

TEST_F(test_constraints, is_convertible_accepts_implicit_conversion_to_other_type)
{
	static_assert(constraints::is_convertible_v<int, implicit_from_int>);
	static_assert(constraints::is_convertible_v<const int&, long>);
	static_assert(!constraints::is_convertible_v<int, explicit_from_int>);
	static_assert(!constraints::is_convertible_v<int, int>);
	static_assert(!constraints::is_convertible_v<const int&, int>);
}

TEST_F(test_constraints, pointer_type_accepts_pointers_and_classes_with_pointer_interface)
{
	static_assert(constraints::pointer_type<int*>);
	static_assert(constraints::pointer_type<std::shared_ptr<int>>);
	static_assert(constraints::pointer_type<std::unique_ptr<int>>);
	static_assert(constraints::pointer_type<pointer_like>);
	static_assert(!constraints::pointer_type<without_arrow>);
	static_assert(!constraints::pointer_type<std::weak_ptr<int>>);
	static_assert(!constraints::pointer_type<int>);
}

TEST_F(test_constraints, mutable_array_accepts_arrays_of_non_const_elements)
{
	static_assert(constraints::mutable_array<int[3]>);
	static_assert(constraints::mutable_array<int (&)[3]>);
	static_assert(constraints::mutable_array<int[2][3]>);
	static_assert(!constraints::mutable_array<const int[3]>);
	static_assert(!constraints::mutable_array<const char (&)[6]>);
	static_assert(!constraints::mutable_array<int*>);
}

TEST_F(test_constraints, condition_variable_notify_needs_noexcept_notifications_and_wait_on_lock)
{
	static_assert(constraints::condition_variable_notify<std::condition_variable, std::unique_lock<std::mutex>>);
	static_assert(constraints::condition_variable_notify<std::condition_variable_any, std::shared_lock<std::shared_mutex>>);
	static_assert(constraints::condition_variable_notify<quiet_condition, std::unique_lock<std::mutex>>);
	static_assert(!constraints::condition_variable_notify<throwing_condition, std::unique_lock<std::mutex>>);
	static_assert(!constraints::condition_variable_notify<std::condition_variable, std::shared_lock<std::shared_mutex>>);
}

TEST_F(test_constraints, condition_variable_pred_needs_wait_with_predicate)
{
	using lock = std::unique_lock<std::mutex>;
	using predicate = bool (*)();

	static_assert(constraints::condition_variable_pred<std::condition_variable, lock, predicate>);
	static_assert(!constraints::condition_variable_pred<quiet_condition, lock, predicate>);
}

TEST_F(test_constraints, semaphore_type_without_largest_value_accepts_every_counting_semaphore)
{
	static_assert(constraints::semaphore_type<std::binary_semaphore>);
	static_assert(constraints::semaphore_type<std::counting_semaphore<5>>);
	static_assert(constraints::semaphore_type<std::counting_semaphore<>>);
	static_assert(!constraints::semaphore_type<std::mutex>);
	static_assert(!constraints::semaphore_type<int>);
}

TEST_F(test_constraints, semaphore_type_with_largest_value_accepts_only_that_semaphore)
{
	static_assert(constraints::semaphore_type<std::binary_semaphore, 1>);
	static_assert(constraints::semaphore_type<std::counting_semaphore<5>, 5>);
	static_assert(!constraints::semaphore_type<std::counting_semaphore<5>, 1>);
	static_assert(!constraints::semaphore_type<std::binary_semaphore, 5>);
	static_assert(!constraints::semaphore_type<std::mutex, 1>);
}

TEST_F(test_constraints, format_output_accepts_narrow_and_wide_string_only)
{
	static_assert(constraints::format_output<std::string>);
	static_assert(constraints::format_output<std::wstring>);
	static_assert(!constraints::format_output<std::u8string>);
	static_assert(!constraints::format_output<const char*>);
}

#if defined(JANECEKVIT_HAS_STD_FORMAT)
TEST_F(test_constraints, has_formatter_tells_enabled_formatter_from_disabled_one)
{
	struct without_formatter
	{
	};

	static_assert(constraints::has_formatter<const int&, char>);
	static_assert(!constraints::has_formatter<without_formatter, char>);
	static_assert(!constraints::has_formatter<std::string, wchar_t>);
}
#endif

} // namespace
} // namespace framework_tests
