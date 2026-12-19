#include "janecekvit/storage/heterogeneous_container.h"

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <functional>
#include <gtest/gtest.h>
#include <initializer_list>
#include <iterator>
#include <list>
#include <memory>
#include <ranges>
#include <string>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
namespace
{
using container_type = storage::heterogeneous_container<>;
using bad_access = container_type::bad_access;
using increase = std::function<void(int&)>;
using describe = std::function<std::string(int)>;

template <class _Container, class _Value>
concept emplaceable = requires(_Container container, _Value value) { container.emplace(std::forward<_Value>(value)); };

struct custom_value
{
	int number = 0;

	void reset()
	{
		number = 0;
	}

	bool operator==(const custom_value&) const = default;
};

struct copy_counter
{
	int* copies = nullptr;

	explicit copy_counter(int& counter)
		: copies(&counter)
	{
	}

	copy_counter(const copy_counter& other)
		: copies(other.copies)
	{
		++*copies;
	}

	copy_counter(copy_counter&& other) noexcept
		: copies(other.copies)
	{
	}

	copy_counter& operator=(const copy_counter&) = delete;
	copy_counter& operator=(copy_counter&&) = delete;
	~copy_counter() = default;
};

using consume = std::function<void(copy_counter)>;

struct order_created : std::function<void(std::string&)>
{
	using function::function;
};

struct order_cancelled : std::function<void(std::string&)>
{
	using function::function;
};

struct versioned_callback : std::function<void(std::string&)>
{
	template <std::invocable<std::string&> _Callback>
	versioned_callback(_Callback callback, int callback_version = 0)
		: function(std::move(callback))
		, version(callback_version)
	{
	}

	int version = 0;
};

void consume_nothing(copy_counter)
{
}

template <class _T>
std::vector<std::remove_const_t<_T>> values_of(const std::list<std::reference_wrapper<_T>>& references)
{
	std::vector<std::remove_const_t<_T>> values;
	for (const auto& reference : references)
		values.emplace_back(reference.get());
	return values;
}

container_type make_container()
{
	return container_type(25, 331, "first"s, "second"s, custom_value{ 5 }, custom_value{ 10 });
}

container_type make_callables()
{
	increase add_ten = [](int& value)
	{
		value += 10;
	};

	increase add_twenty = [](int& value)
	{
		value += 20;
	};

	describe first = [](int value)
	{
		return "first " + std::to_string(value);
	};

	describe second = [](int value)
	{
		return "second " + std::to_string(value);
	};

	return container_type(add_ten, add_twenty, first, second);
}

class test_heterogeneous_container : public ::testing::Test
{
};

class test_heterogeneous_container_types_without_values : public ::testing::TestWithParam<unsigned>
{
};

class test_heterogeneous_container_erase_if : public ::testing::TestWithParam<std::pair<int, std::vector<int>>>
{
};

TEST_F(test_heterogeneous_container, values_are_grouped_by_type_in_order_of_insertion)
{
	const container_type container(1, "one"s, 2, "two"s, 3);

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "one", "two" }));
}

TEST_F(test_heterogeneous_container, emplace_adds_values_after_stored_ones)
{
	container_type container(1);

	container.emplace(2, "two"s);
	container.emplace(3);

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "two" }));
}

TEST_F(test_heterogeneous_container, tuple_is_unpacked_into_its_elements)
{
	const container_type container(1, std::make_tuple(2, "text"s), 3);

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "text" }));
	ASSERT_EQ(container.size(), size_t{ 4 });
}

TEST_F(test_heterogeneous_container, initializer_list_is_unpacked_into_its_elements)
{
	const container_type container(std::initializer_list<int>{ 1, 2 }, 3);

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(container.size(), size_t{ 3 });
}

TEST_F(test_heterogeneous_container, string_literal_is_stored_as_pointer_to_const_char)
{
	const container_type container("text");

	ASSERT_STREQ(container.first<const char*>(), "text");
}

TEST_F(test_heterogeneous_container, size_of_type_counts_its_values)
{
	const auto container = make_container();

	ASSERT_EQ(container.size<int>(), size_t{ 2 });
	ASSERT_EQ(container.size<custom_value>(), size_t{ 2 });
	ASSERT_EQ(container.size<float>(), size_t{ 0 });
}

TEST_F(test_heterogeneous_container, size_without_type_counts_values_of_every_type)
{
	const auto container = make_container();

	ASSERT_EQ(container.size(), size_t{ 6 });
}

TEST_F(test_heterogeneous_container, empty_tells_whether_type_has_no_value)
{
	const auto container = make_container();

	ASSERT_FALSE(container.empty<int>());
	ASSERT_TRUE(container.empty<float>());
}

TEST_F(test_heterogeneous_container, empty_without_type_tells_whether_container_has_no_value)
{
	const container_type filled(1);
	const container_type blank;

	ASSERT_FALSE(filled.empty());
	ASSERT_TRUE(blank.empty());
}

TEST_F(test_heterogeneous_container, contains_tells_whether_type_has_value)
{
	const auto container = make_container();

	ASSERT_TRUE(container.contains<int>());
	ASSERT_TRUE(container.contains<custom_value>());
	ASSERT_FALSE(container.contains<float>());
}

TEST_F(test_heterogeneous_container, clear_of_type_removes_values_of_that_type_only)
{
	auto container = make_container();

	container.clear<int>();

	ASSERT_EQ(container.size<int>(), size_t{ 0 });
	ASSERT_EQ(container.size(), size_t{ 4 });
}

TEST_F(test_heterogeneous_container, clear_without_type_removes_values_of_every_type)
{
	auto container = make_container();

	container.clear();

	ASSERT_EQ(container.size(), size_t{ 0 });
}

TEST_F(test_heterogeneous_container, clear_of_missing_type_does_nothing)
{
	container_type container(1);

	ASSERT_NO_THROW(container.clear<std::string>());
	ASSERT_EQ(container.size(), size_t{ 1 });
}

TEST_F(test_heterogeneous_container, reserve_adds_no_value)
{
	container_type container;

	container.reserve<int>(5);

	ASSERT_EQ(container.size(), size_t{ 0 });
	ASSERT_FALSE(container.contains<int>());
	ASSERT_EQ(container.begin(), container.end());
}

TEST_F(test_heterogeneous_container, first_gives_reference_to_first_value_of_type)
{
	auto container = make_container();

	container.first<int>() = 40;
	container.first<custom_value>().number = 100;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 40, 331 }));
	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 100 }, { 10 } }));
}

TEST_F(test_heterogeneous_container, first_of_const_container_reads_first_value)
{
	const auto container = make_container();

	ASSERT_EQ(container.first<int>(), 25);
	ASSERT_EQ(container.first<std::string>(), "first"s);
	ASSERT_EQ(container.first<custom_value>(), custom_value{ 5 });
}

TEST_F(test_heterogeneous_container, first_of_missing_type_throws_bad_access)
{
	const auto container = make_container();

	ASSERT_THROW(std::ignore = container.first<float>(), bad_access);
}

TEST_F(test_heterogeneous_container, first_of_cleared_type_throws_bad_access)
{
	auto container = make_container();
	container.clear<int>();

	ASSERT_THROW(std::ignore = container.first<int>(), bad_access);
}

TEST_F(test_heterogeneous_container, find_gives_pointer_to_first_value_of_type)
{
	auto container = make_container();

	*container.find<int>() = 40;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 40, 331 }));
}

TEST_F(test_heterogeneous_container, find_of_type_without_value_gives_null)
{
	auto container = make_container();
	container.clear<int>();

	ASSERT_EQ(container.find<float>(), nullptr);
	ASSERT_EQ(container.find<int>(), nullptr);
}

TEST_F(test_heterogeneous_container, first_of_const_qualified_type_reads_stored_value)
{
	const auto container = make_container();

	ASSERT_EQ(container.first<const int>(), 25);
	ASSERT_EQ(container.first<const custom_value>(), custom_value{ 5 });
}

TEST_F(test_heterogeneous_container, values_of_type_are_listed_in_order)
{
	const auto container = make_container();

	ASSERT_TRUE(std::ranges::equal(container.values<std::string>(), std::vector<std::string>{ "first", "second" }));
	ASSERT_TRUE(std::ranges::equal(container.values<custom_value>(), std::vector<custom_value>{ { 5 }, { 10 } }));
}

TEST_F(test_heterogeneous_container, values_of_missing_type_are_empty_range)
{
	const auto container = make_container();

	ASSERT_TRUE(std::ranges::empty(container.values<float>()));
}

TEST_F(test_heterogeneous_container, values_write_to_stored_values)
{
	auto container = make_container();

	for (auto& number : container.values<int>())
		number += 1;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 26, 332 }));
}

TEST_F(test_heterogeneous_container, set_replaces_every_value_of_type)
{
	auto container = make_container();

	container.set<custom_value>(custom_value{ 7 });

	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 7 } }));
	ASSERT_EQ(container.size(), size_t{ 5 });
}

TEST_F(test_heterogeneous_container, set_of_missing_type_stores_converted_value)
{
	container_type container;

	container.set<std::string>("text");

	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "text" }));
}

TEST_F(test_heterogeneous_container, set_accepts_value_of_same_container)
{
	auto container = make_container();

	container.set<std::string>(container.get<std::string>(1));

	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "second" }));
}

TEST_F(test_heterogeneous_container, get_lists_values_of_type_in_order)
{
	const auto container = make_container();

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 25, 331 }));
	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 5 }, { 10 } }));
}

TEST_F(test_heterogeneous_container, get_of_missing_type_gives_empty_list)
{
	const auto container = make_container();

	ASSERT_EQ(values_of(container.get<float>()), std::vector<float>{});
}

TEST_F(test_heterogeneous_container, references_listed_by_get_write_to_stored_values)
{
	auto container = make_container();

	for (auto& reference : container.get<int>())
		reference.get() += 1;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 26, 332 }));
}

TEST_F(test_heterogeneous_container, get_with_position_gives_reference_to_value)
{
	auto container = make_container();

	container.get<int>(1) = 200;
	container.get<custom_value>(1).number = 500;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 25, 200 }));
	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 5 }, { 500 } }));
}

TEST_F(test_heterogeneous_container, get_with_position_of_const_container_reads_value)
{
	const auto container = make_container();

	ASSERT_EQ(container.get<int>(1), 331);
	ASSERT_EQ(container.get<std::string>(1), "second"s);
	ASSERT_EQ(container.get<custom_value>(1), custom_value{ 10 });
}

TEST_F(test_heterogeneous_container, get_with_position_equal_to_count_throws_bad_access_naming_position)
{
	const auto container = make_container();
	std::string message;

	try
	{
		std::ignore = container.get<int>(2);
	}
	catch (const bad_access& missing)
	{
		message = missing.what();
	}

	ASSERT_NE(message.find("Cannot retrieve value on position 2"), std::string::npos);
}

TEST_F(test_heterogeneous_container, const_container_gives_const_access)
{
	using const_container = const container_type&;
	using mutable_container = container_type&;
	const bool first_is_const = std::is_same_v<decltype(std::declval<const_container>().first<int>()), const int&>;
	const bool find_is_const = std::is_same_v<decltype(std::declval<const_container>().find<int>()), const int*>;
	const bool position_is_const = std::is_same_v<decltype(std::declval<const_container>().get<int>(0)), const int&>;
	const bool values_are_const = std::is_same_v<decltype(*std::declval<const_container>().values<int>().begin()), const int&>;
	const bool list_is_const = std::is_same_v<decltype(std::declval<const_container>().get<int>()), std::list<std::reference_wrapper<const int>>>;
	const bool first_is_mutable = std::is_same_v<decltype(std::declval<mutable_container>().first<int>()), int&>;

	ASSERT_TRUE(first_is_const);
	ASSERT_TRUE(find_is_const);
	ASSERT_TRUE(position_is_const);
	ASSERT_TRUE(values_are_const);
	ASSERT_TRUE(list_is_const);
	ASSERT_TRUE(first_is_mutable);
}

TEST_F(test_heterogeneous_container, bad_access_of_missing_type_names_requested_type)
{
	const container_type container;
	std::type_index requested = typeid(void);

	try
	{
		std::ignore = container.first<float>();
	}
	catch (const bad_access& missing)
	{
		requested = missing.type_info();
	}

	ASSERT_EQ(requested, std::type_index(typeid(float)));
}

TEST_F(test_heterogeneous_container, bad_access_of_missing_type_says_type_is_not_in_container)
{
	const container_type container;
	std::string message;

	try
	{
		std::ignore = container.first<float>();
	}
	catch (const bad_access& missing)
	{
		message = missing.what();
	}

	ASSERT_NE(message.find("heterogeneous_container: Cannot find type in container."), std::string::npos);
}

TEST_F(test_heterogeneous_container, visit_changes_every_value_of_type)
{
	auto container = make_container();

	container.visit<int>([](int& value)
		{
			value += 100;
		});
	container.visit<custom_value>([](custom_value& value)
		{
			value.number += 100;
		});

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 125, 431 }));
	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 105 }, { 110 } }));
}

TEST_F(test_heterogeneous_container, visit_of_const_container_reads_values_in_order)
{
	const auto container = make_container();
	std::vector<int> visited;

	container.visit<int>([&visited](const int& value)
		{
			visited.emplace_back(value);
		});

	ASSERT_EQ(visited, (std::vector<int>{ 25, 331 }));
}

TEST_F(test_heterogeneous_container, visit_accepts_pointer_to_member_function)
{
	auto container = make_container();

	container.visit<custom_value>(&custom_value::reset);

	ASSERT_EQ(values_of(container.get<custom_value>()), (std::vector<custom_value>{ { 0 }, { 0 } }));
}

TEST_F(test_heterogeneous_container, visit_accepts_callable_that_changes_its_state)
{
	auto container = make_container();

	container.visit<int>([position = 0](int& value) mutable
		{
			value = position++;
		});

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 0, 1 }));
}

TEST_F(test_heterogeneous_container, visit_of_missing_type_visits_nothing)
{
	const auto container = make_container();
	std::vector<float> visited;

	container.visit<float>([&visited](const float& value)
		{
			visited.emplace_back(value);
		});

	ASSERT_EQ(visited, std::vector<float>{});
}

TEST_F(test_heterogeneous_container, call_first_invokes_first_callable_of_type)
{
	const auto container = make_callables();
	int number = 5;

	container.call_first<increase>(number);

	ASSERT_EQ(number, 15);
}

TEST_F(test_heterogeneous_container, call_invokes_callable_at_position)
{
	const auto container = make_callables();
	int number = 5;

	container.call<increase>(1, number);

	ASSERT_EQ(number, 25);
}

TEST_F(test_heterogeneous_container, call_returns_result_of_callable)
{
	const auto container = make_callables();

	ASSERT_EQ(container.call_first<describe>(7), "first 7"s);
	ASSERT_EQ(container.call<describe>(1, 7), "second 7"s);
}

TEST_F(test_heterogeneous_container, call_of_missing_type_throws_bad_access)
{
	const auto container = make_callables();

	ASSERT_THROW(container.call_first<std::function<void()>>(), bad_access);
	ASSERT_THROW(container.call<std::function<void()>>(0), bad_access);
}

TEST_F(test_heterogeneous_container, call_all_of_missing_type_returns_no_results)
{
	const container_type container;

	ASSERT_EQ(container.call_all<describe>(7), std::list<std::string>{});
}

TEST_F(test_heterogeneous_container, call_all_invokes_every_callable_of_type)
{
	const auto container = make_callables();
	int number = 0;

	container.call_all<increase>(number);

	ASSERT_EQ(number, 30);
}

TEST_F(test_heterogeneous_container, call_all_returns_results_in_order_of_insertion)
{
	const auto container = make_callables();

	ASSERT_EQ(container.call_all<describe>(7), (std::list<std::string>{ "first 7", "second 7" }));
}

TEST_F(test_heterogeneous_container, call_all_does_not_move_arguments)
{
	const std::string text = "long enough to skip small string optimization";
	container_type container;
	std::vector<std::string> received;
	for (int i = 0; i < 2; i++)
	{
		container.emplace(std::function<void(std::string)>([&received](std::string value)
			{
				received.emplace_back(std::move(value));
			}));
	}

	container.call_all<std::function<void(std::string)>>(std::string(text));

	ASSERT_EQ(received, (std::vector<std::string>{ text, text }));
}

TEST_F(test_heterogeneous_container, call_all_forwards_rvalue_to_every_callback)
{
	const std::string text = "long enough to skip small string optimization";
	container_type container;
	std::vector<std::string> received;
	for (int i = 0; i < 2; i++)
	{
		container.emplace(std::function<void(std::string&&)>([&received](std::string&& value)
			{
				received.emplace_back(std::move(value));
			}));
	}

	container.call_all<std::function<void(std::string&&)>>(std::string(text));

	ASSERT_EQ(received, (std::vector<std::string>{ text, text }));
}

TEST_F(test_heterogeneous_container, call_all_copies_rvalue_argument_for_every_callable_but_last)
{
	const consume callable = consume_nothing;
	const container_type container(callable, callable, callable);
	int copies = 0;

	container.call_all<consume>(copy_counter(copies));

	ASSERT_EQ(copies, 2);
}

TEST_F(test_heterogeneous_container, emplace_of_chosen_type_converts_value_to_it)
{
	container_type container;

	container.emplace<order_created>([](std::string& log)
		{
			log += "created";
		});

	ASSERT_EQ(container.size<order_created>(), size_t{ 1 });
	ASSERT_EQ(container.size(), size_t{ 1 });
}

TEST_F(test_heterogeneous_container, emplace_of_chosen_type_passes_every_argument_to_its_constructor)
{
	container_type container;

	container.emplace<versioned_callback>([](std::string& log)
		{
			log += "created";
		},
		2);

	ASSERT_EQ(container.size(), size_t{ 1 });
	ASSERT_EQ(container.first<versioned_callback>().version, 2);
}

TEST_F(test_heterogeneous_container, emplace_of_chosen_type_copies_lvalue_of_that_type)
{
	const std::string text = "text";
	container_type container;

	container.emplace<std::string>(text);

	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "text" }));
}

TEST_F(test_heterogeneous_container, emplace_with_type_for_every_argument_stores_every_value)
{
	container_type container;

	container.emplace<long, std::string>(1, "two");

	ASSERT_EQ(values_of(container.get<long>()), (std::vector<long>{ 1 }));
	ASSERT_EQ(values_of(container.get<std::string>()), (std::vector<std::string>{ "two" }));
}

TEST_F(test_heterogeneous_container, events_with_same_signature_are_called_separately)
{
	container_type container;
	container.emplace<order_created>([](std::string& log)
		{
			log += "created";
		});
	container.emplace<order_cancelled>([](std::string& log)
		{
			log += "cancelled";
		});
	std::string log;

	container.call_all<order_cancelled>(log);

	ASSERT_EQ(log, "cancelled"s);
}

TEST_F(test_heterogeneous_container, callbacks_of_event_run_in_order_of_insertion)
{
	container_type container;
	for (const auto& name : { "first "s, "second "s, "third "s })
	{
		container.emplace<order_created>([name](std::string& log)
			{
				log += name;
			});
	}
	std::string log;

	container.call_all<order_created>(log);

	ASSERT_EQ(log, "first second third "s);
}

TEST_P(test_heterogeneous_container_erase_if, matching_values_are_removed_and_rest_keeps_order)
{
	const auto& [erased_below, kept] = GetParam();
	container_type container(3, 1, "text"s, 4, 2);

	const size_t count = container.erase_if<int>([limit = erased_below](int value)
		{
			return value < limit;
		});

	ASSERT_EQ(count, 4 - kept.size());
	ASSERT_EQ(values_of(container.get<int>()), kept);
	ASSERT_EQ(container.size(), kept.size() + 1);
	ASSERT_EQ(std::distance(container.begin(), container.end()), std::ssize(kept) + 1);
}

INSTANTIATE_TEST_SUITE_P(none_some_and_all, test_heterogeneous_container_erase_if,
	::testing::Values(
		std::pair(1, std::vector{ 3, 1, 4, 2 }),
		std::pair(3, std::vector{ 3, 4 }),
		std::pair(5, std::vector<int>{})));

TEST_F(test_heterogeneous_container, erase_if_of_missing_type_removes_nothing)
{
	container_type container(1);

	const size_t count = container.erase_if<std::string>([](const std::string&)
		{
			return true;
		});

	ASSERT_EQ(count, size_t{ 0 });
	ASSERT_EQ(container.size(), size_t{ 1 });
}

TEST_F(test_heterogeneous_container, erase_if_destroys_removed_callback_and_keeps_others_callable)
{
	auto captured = std::make_shared<std::string>("old ");
	const std::weak_ptr<std::string> observer = captured;
	container_type container;
	container.emplace<versioned_callback>([captured = std::move(captured)](std::string& log)
		{
			log += *captured;
		},
		1);
	for (const auto& name : { "second "s, "third "s })
	{
		container.emplace<versioned_callback>([name](std::string& log)
			{
				log += name;
			},
			2);
	}
	std::string log;

	container.erase_if<versioned_callback>([](const versioned_callback& callback)
		{
			return callback.version == 1;
		});
	container.call_all<versioned_callback>(log);

	ASSERT_TRUE(observer.expired());
	ASSERT_EQ(log, "second third "s);
}

TEST_F(test_heterogeneous_container, user_type_joins_known_types)
{
	using extended_container = storage::heterogeneous_container<std::shared_ptr<int>>;
	const bool known_by_default = container_type::is_known_type<std::shared_ptr<int>>;
	const bool known_when_given = extended_container::is_known_type<std::shared_ptr<int>>;
	const bool default_type_stays_known = extended_container::is_known_type<int>;

	ASSERT_FALSE(known_by_default);
	ASSERT_TRUE(known_when_given);
	ASSERT_TRUE(default_type_stays_known);
}

TEST_F(test_heterogeneous_container, value_of_user_type_is_stored_and_read)
{
	const storage::heterogeneous_container<std::shared_ptr<int>> container(std::make_shared<int>(5), 1);

	ASSERT_EQ(*container.first<std::shared_ptr<int>>(), 5);
	ASSERT_EQ(container.first<int>(), 1);
}

TEST_F(test_heterogeneous_container, user_type_equal_to_default_known_type_is_accepted)
{
	const storage::heterogeneous_container<int> container(6);

	ASSERT_EQ(container.first<int>(), 6);
}

TEST_F(test_heterogeneous_container, size_t_value_is_read_back_as_size_t)
{
	const container_type container(size_t{ 5 });

	ASSERT_EQ(container.first<size_t>(), size_t{ 5 });
}

TEST_F(test_heterogeneous_container, default_container_is_empty_range)
{
	const container_type container;

	ASSERT_EQ(container.begin(), container.end());
}

TEST_F(test_heterogeneous_container, iterator_is_forward_iterator)
{
	const bool iterates_forward = std::forward_iterator<container_type::iterator>;
	const bool iterates_forward_over_const = std::forward_iterator<container_type::const_iterator>;
	const bool is_range = std::ranges::forward_range<container_type>;
	const bool is_const_range = std::ranges::forward_range<const container_type>;

	ASSERT_TRUE(iterates_forward);
	ASSERT_TRUE(iterates_forward_over_const);
	ASSERT_TRUE(is_range);
	ASSERT_TRUE(is_const_range);
}

TEST_F(test_heterogeneous_container, iteration_visits_every_value)
{
	const auto container = make_container();

	ASSERT_EQ(std::distance(container.begin(), container.end()), 6);
}

TEST_F(test_heterogeneous_container, is_type_tells_type_of_item)
{
	const auto container = make_container();

	const auto numbers = std::ranges::count_if(container, [](const container_type::item& element)
		{
			return element.is_type<int>();
		});
	const auto custom_values = std::ranges::count_if(container, [](const container_type::item& element)
		{
			return element.is_type<custom_value>();
		});
	const auto floats = std::ranges::count_if(container, [](const container_type::item& element)
		{
			return element.is_type<float>();
		});

	ASSERT_EQ(numbers, 2);
	ASSERT_EQ(custom_values, 2);
	ASSERT_EQ(floats, 0);
}

TEST_F(test_heterogeneous_container, iteration_gives_items_that_write_to_stored_values)
{
	auto container = make_container();

	for (auto& element : container)
	{
		if (element.is_type<int>())
			element.get<int>() += 100;
	}

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 125, 431 }));
}

TEST_F(test_heterogeneous_container, item_rejects_value_of_another_type)
{
	container_type container(1);

	ASSERT_THROW(*container.begin() = container_type::item("text"s), bad_access);
	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 1 }));
}

TEST_F(test_heterogeneous_container, item_takes_value_of_same_type)
{
	container_type container(1);
	const container_type::item replacement(2);

	*container.begin() = replacement;

	ASSERT_EQ(values_of(container.get<int>()), (std::vector<int>{ 2 }));
}

TEST_F(test_heterogeneous_container, assigned_container_takes_values_of_other_types)
{
	container_type target(1, 2.5, 'c');
	const container_type source("text"s, custom_value{ 5 });

	target = source;

	ASSERT_EQ(target.size(), size_t{ 2 });
	ASSERT_EQ(target.first<std::string>(), "text"s);
	ASSERT_EQ(target.first<custom_value>(), custom_value{ 5 });
}

TEST_F(test_heterogeneous_container, arrow_of_iterator_reaches_item)
{
	const container_type container(1);

	ASSERT_TRUE(container.begin()->is_type<int>());
	ASSERT_EQ(container.begin()->get<int>(), 1);
}

TEST_F(test_heterogeneous_container, post_increment_of_iterator_returns_previous_position)
{
	container_type container(1, 2);
	auto position = container.begin();

	const auto previous = position++;

	ASSERT_EQ(previous, container.begin());
	ASSERT_NE(position, container.begin());
}

TEST_P(test_heterogeneous_container_types_without_values, iteration_visits_stored_values_only)
{
	const unsigned filled_types = GetParam();
	container_type container;
	container.reserve<int>(1);
	container.reserve<double>(1);
	container.reserve<std::string>(1);
	container.reserve<char>(1);

	if ((filled_types & 1U) != 0)
		container.emplace(1);
	if ((filled_types & 2U) != 0)
		container.emplace(1.5);
	if ((filled_types & 4U) != 0)
		container.emplace("text"s);
	if ((filled_types & 8U) != 0)
		container.emplace('c');

	ASSERT_EQ(std::distance(container.begin(), container.end()), std::popcount(filled_types));
}

INSTANTIATE_TEST_SUITE_P(every_choice_of_four_types, test_heterogeneous_container_types_without_values, ::testing::Range(0U, 16U));

TEST_F(test_heterogeneous_container, copy_from_non_const_lvalue)
{
	container_type source(1, 2, 3);
	container_type copy(source);

	ASSERT_EQ(size_t{ 3 }, copy.size());
	ASSERT_FALSE(copy.contains<container_type>());
}

TEST_F(test_heterogeneous_container, moved_container_holds_values_of_source)
{
	auto source = make_container();

	const container_type moved(std::move(source));

	ASSERT_EQ(moved.size(), size_t{ 6 });
	ASSERT_FALSE(moved.contains<container_type>());
}

TEST_F(test_heterogeneous_container, single_value_does_not_convert_to_container)
{
	const bool converts = std::is_convertible_v<int, container_type>;
	const bool constructs = std::is_constructible_v<container_type, int>;
	const container_type listed = { 1, 2.5 };

	ASSERT_FALSE(converts);
	ASSERT_TRUE(constructs);
	ASSERT_EQ(listed.size(), size_t{ 2 });
}

TEST_F(test_heterogeneous_container, mutable_array_is_rejected)
{
	using character_buffer = char[16];
	using wide_buffer = wchar_t[16];
	using number_buffer = int[4];

	const bool constructs_from_buffer = std::is_constructible_v<container_type, character_buffer&>;
	const bool constructs_from_later_buffer = std::is_constructible_v<container_type, int, wide_buffer&>;
	const bool item_constructs_from_buffer = std::is_constructible_v<container_type::item, character_buffer&>;
	const bool emplaces_buffer = emplaceable<container_type, number_buffer&>;

	ASSERT_FALSE(constructs_from_buffer);
	ASSERT_FALSE(constructs_from_later_buffer);
	ASSERT_FALSE(item_constructs_from_buffer);
	ASSERT_FALSE(emplaces_buffer);
}

TEST_F(test_heterogeneous_container, const_array_and_pointer_are_accepted)
{
	using literal = const char[5];

	const bool constructs_from_literal = std::is_constructible_v<container_type, literal&>;
	const bool constructs_from_pointer = std::is_constructible_v<container_type, char*>;
	const bool emplaces_literal = emplaceable<container_type, literal&>;

	ASSERT_TRUE(constructs_from_literal);
	ASSERT_TRUE(constructs_from_pointer);
	ASSERT_TRUE(emplaces_literal);
}

#if defined(JANECEKVIT_TEST_MOVE_ONLY_VALUE_IS_REJECTED)
TEST_F(test_heterogeneous_container, move_only_value_is_rejected)
{
	const container_type container(std::make_unique<int>(5));
	ASSERT_EQ(container.size(), size_t{ 1 });
}
#endif
} // namespace
} // namespace framework_tests
