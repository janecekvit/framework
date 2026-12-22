#include "janecekvit/synchronization/concurrent.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <gtest/gtest.h>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <stack>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace janecekvit;
using namespace janecekvit::synchronization;
using namespace std::chrono_literals;

namespace framework_tests
{
namespace
{
constexpr int increments_per_writer = 500000;
constexpr auto wait_timeout = 10s;

using numbers_owner = concurrent::vector<int>;
using tracked_numbers_owner = concurrent::resource_owner_debug<std::vector<int>>;
using runtime_numbers_owner = concurrent::resource_owner_runtime<std::vector<int>>;

template <class _Result>
[[nodiscard]] bool finishes_in_time(const std::future<_Result>& task)
{
	return task.wait_for(wait_timeout) == std::future_status::ready;
}

void append_four(std::vector<int>& numbers)
{
	numbers.emplace_back(4);
}

[[nodiscard]] size_t count_of(const std::vector<int>& numbers)
{
	return numbers.size();
}

struct release_probe
{
	release_probe() = default;
	release_probe(const release_probe&) = delete;
	release_probe(release_probe&&) = delete;
	release_probe& operator=(const release_probe&) = delete;
	release_probe& operator=(release_probe&&) = delete;

	~release_probe()
	{
		if (released != nullptr)
			released->set_value();
	}

	std::promise<void>* released = nullptr;
};

struct resource_failing_to_move
{
	resource_failing_to_move() = default;
	resource_failing_to_move(const resource_failing_to_move&) = default;

	resource_failing_to_move(resource_failing_to_move&&)
	{
		throw std::runtime_error("move failed");
	}

	resource_failing_to_move& operator=(const resource_failing_to_move&) = default;
	resource_failing_to_move& operator=(resource_failing_to_move&&) = default;
	~resource_failing_to_move() = default;
};

struct doubled_index
{
	using value_type = int;

	int operator[](int index) const
	{
		return index * 2;
	}
};

template <class _Resource, class _Value>
concept can_set = requires(const typename concurrent::resource_owner<_Resource>::exclusive_holder_type& holder, _Value&& value) { holder.set(std::forward<_Value>(value)); };

class test_concurrent : public ::testing::Test
{
protected:
	void TearDown() override
	{
		lock_tracking_runtime::clear_logging_callback();
		lock_tracking_runtime::disable_tracking();
	}
};

TEST_F(test_concurrent, default_owner_holds_value_initialized_resource)
{
	concurrent::resource_owner<int> owner;

	ASSERT_EQ(owner.concurrent().get(), 0);
}

TEST_F(test_concurrent, owner_built_from_value_holds_it)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, owner_is_built_from_its_resource_only_explicitly)
{
	static_assert(std::is_constructible_v<numbers_owner, std::vector<int>>);
	static_assert(!std::is_convertible_v<std::vector<int>, numbers_owner>);
}

TEST_F(test_concurrent, exclusive_arrow_changes_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	owner.exclusive()->emplace_back(4);

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, exclusive_get_changes_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	owner.exclusive().get().emplace_back(4);

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, exclusive_call_operator_changes_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	owner.exclusive()().emplace_back(4);

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, exclusive_holder_converts_to_mutable_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	append_four(owner.exclusive());

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, exclusive_subscript_changes_element)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	{
		auto scope = owner.exclusive();
		scope[1] = 20;
	}

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 1, 20, 3 }));
}

TEST_F(test_concurrent, exclusive_subscript_adds_missing_key_of_map)
{
	concurrent::map<int, int> owner;

	{
		auto scope = owner.exclusive();
		scope[5] = 50;
	}

	ASSERT_EQ(owner.concurrent()->at(5), 50);
}

TEST_F(test_concurrent, exclusive_iteration_changes_elements)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	for (auto& number : owner.exclusive())
		number *= 10;

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 10, 20, 30 }));
}

TEST_F(test_concurrent, exclusive_size_counts_elements)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.exclusive().size(), size_t{ 3 });
}

TEST_F(test_concurrent, concurrent_arrow_reads_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.concurrent()->back(), 3);
}

TEST_F(test_concurrent, concurrent_call_operator_reads_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.concurrent()(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, concurrent_holder_converts_to_const_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(count_of(owner.concurrent()), size_t{ 3 });
}

TEST_F(test_concurrent, concurrent_subscript_reads_element)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.concurrent()[1], 2);
}

TEST_F(test_concurrent, concurrent_subscript_reads_element_of_proxy_container)
{
	const concurrent::vector<bool> owner(std::vector<bool>{ false, true });

	ASSERT_TRUE(owner.concurrent()[1]);
}

TEST_F(test_concurrent, exclusive_subscript_changes_element_of_proxy_container)
{
	concurrent::vector<bool> owner(std::vector<bool>{ false, false });

	{
		auto scope = owner.exclusive();
		scope[1] = true;
	}

	ASSERT_EQ(owner.concurrent().get(), (std::vector<bool>{ false, true }));
}

TEST_F(test_concurrent, subscript_of_constant_exclusive_holder_reads_element_of_proxy_container)
{
	concurrent::vector<bool> owner(std::vector<bool>{ false, true });
	const auto scope = owner.exclusive();

	ASSERT_TRUE(scope[1]);
}

TEST_F(test_concurrent, subscript_of_constant_exclusive_holder_reaches_map_value)
{
	concurrent::map<int, std::string> owner;
	owner.exclusive()->emplace(1, "one");
	const auto scope = owner.exclusive();

	ASSERT_EQ(scope[1], "one");
}

TEST_F(test_concurrent, subscript_of_exclusive_holder_follows_its_constness)
{
	using writer_type = decltype(std::declval<numbers_owner&>().exclusive());

	static_assert(std::is_same_v<decltype(std::declval<writer_type&>()[0]), int&>);
	static_assert(std::is_same_v<decltype(std::declval<const writer_type&>()[0]), const int&>);
}

TEST_F(test_concurrent, concurrent_iteration_visits_elements)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	std::vector<int> visited;

	for (const auto& number : owner.concurrent())
		visited.emplace_back(number);

	ASSERT_EQ(visited, (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, concurrent_size_counts_elements)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(owner.concurrent().size(), size_t{ 3 });
}

TEST_F(test_concurrent, concurrent_holder_gives_read_only_access)
{
	using reader_type = decltype(std::declval<const numbers_owner&>().concurrent());

	static_assert(std::is_same_v<decltype(std::declval<reader_type&>().get()), const std::vector<int>&>);
	static_assert(std::is_same_v<decltype(std::declval<reader_type&>()()), const std::vector<int>&>);
	static_assert(std::is_same_v<decltype(std::declval<reader_type&>().operator->()), const std::vector<int>*>);
	static_assert(std::is_same_v<decltype(std::declval<reader_type&>()[0]), const int&>);
	static_assert(std::is_same_v<decltype(std::declval<reader_type&>().begin()), std::vector<int>::const_iterator>);
	static_assert(std::is_convertible_v<reader_type, const std::vector<int>&>);
	static_assert(!std::is_convertible_v<reader_type, std::vector<int>&>);
}

TEST_F(test_concurrent, set_replaces_resource_with_moved_value)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	std::vector<int> replacement{ 7, 8 };

	owner.exclusive().set(std::move(replacement));

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 7, 8 }));
	ASSERT_TRUE(replacement.empty());
}

TEST_F(test_concurrent, set_replaces_resource_with_copy_of_lvalue)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	const std::vector<int> replacement{ 7, 8 };

	owner.exclusive().set(replacement);

	ASSERT_EQ(owner.concurrent().get(), replacement);
}

TEST_F(test_concurrent, set_builds_resource_from_convertible_value)
{
	concurrent::resource_owner<std::string> owner;

	owner.exclusive().set("text");

	ASSERT_EQ(owner.concurrent().get(), "text");
}

TEST_F(test_concurrent, swap_exchanges_resource_with_given_object)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	std::vector<int> other{ 7, 8 };

	owner.exclusive().swap(other);

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 7, 8 }));
	ASSERT_EQ(other, (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, move_gives_resource_away)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });

	const auto taken = owner.exclusive().move();

	ASSERT_EQ(taken, (std::vector<int>{ 1, 2, 3 }));
	ASSERT_TRUE(owner.concurrent()->empty());
}

TEST_F(test_concurrent, exception_from_move_of_resource_leaves_move)
{
	concurrent::resource_owner<resource_failing_to_move> owner;

	ASSERT_THROW(std::ignore = owner.exclusive().move(), std::runtime_error);
}

TEST_F(test_concurrent, exception_from_move_of_resource_leaves_swap)
{
	concurrent::resource_owner<resource_failing_to_move> owner;
	resource_failing_to_move other;

	ASSERT_THROW(owner.exclusive().swap(other), std::runtime_error);
}

TEST_F(test_concurrent, unlocked_exclusive_holder_gives_no_access_to_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	std::vector<int> other;
	auto scope = owner.exclusive();

	scope.unlock();

	ASSERT_THROW(std::ignore = scope->size(), std::system_error);
	ASSERT_THROW(std::ignore = scope.get(), std::system_error);
	ASSERT_THROW(std::ignore = scope(), std::system_error);
	ASSERT_THROW(append_four(scope), std::system_error);
	ASSERT_THROW(std::ignore = scope[0], std::system_error);
	ASSERT_THROW(std::ignore = std::as_const(scope)[0], std::system_error);
	ASSERT_THROW(std::ignore = scope.begin(), std::system_error);
	ASSERT_THROW(std::ignore = scope.end(), std::system_error);
	ASSERT_THROW(std::ignore = scope.size(), std::system_error);
	ASSERT_THROW(scope.set(other), std::system_error);
	ASSERT_THROW(scope.swap(other), std::system_error);
	ASSERT_THROW(std::ignore = scope.move(), std::system_error);
}

TEST_F(test_concurrent, unlocked_concurrent_holder_gives_no_access_to_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.concurrent();

	scope.unlock();

	ASSERT_THROW(std::ignore = scope->size(), std::system_error);
	ASSERT_THROW(std::ignore = scope.get(), std::system_error);
	ASSERT_THROW(std::ignore = scope(), std::system_error);
	ASSERT_THROW(std::ignore = count_of(scope), std::system_error);
	ASSERT_THROW(std::ignore = scope[0], std::system_error);
	ASSERT_THROW(std::ignore = scope.begin(), std::system_error);
	ASSERT_THROW(std::ignore = scope.end(), std::system_error);
	ASSERT_THROW(std::ignore = scope.size(), std::system_error);
}

TEST_F(test_concurrent, exclusive_holder_locked_again_sees_change_made_meanwhile)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.exclusive();
	scope.unlock();
	owner.exclusive()->emplace_back(4);

	scope.lock();

	ASSERT_EQ(scope.get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, concurrent_holder_locked_again_sees_change_made_meanwhile)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.concurrent();
	scope.unlock();
	owner.exclusive()->emplace_back(4);

	scope.lock();

	ASSERT_EQ(scope.get(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_concurrent, moved_exclusive_holder_reaches_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.exclusive();

	auto moved_scope = std::move(scope);

	ASSERT_EQ(moved_scope.get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, moved_concurrent_holder_reaches_resource)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.concurrent();

	auto moved_scope = std::move(scope);

	ASSERT_EQ(moved_scope.get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, move_assigned_exclusive_holder_reaches_resource_of_new_owner)
{
	numbers_owner first(std::vector<int>{ 1, 2, 3 });
	numbers_owner second(std::vector<int>{ 7, 8 });
	auto scope = first.exclusive();

	scope = second.exclusive();

	ASSERT_EQ(scope.get(), (std::vector<int>{ 7, 8 }));
}

TEST_F(test_concurrent, move_assigned_concurrent_holder_reaches_resource_of_new_owner)
{
	numbers_owner first(std::vector<int>{ 1, 2, 3 });
	numbers_owner second(std::vector<int>{ 7, 8 });
	auto scope = first.concurrent();

	scope = second.concurrent();

	ASSERT_EQ(scope.get(), (std::vector<int>{ 7, 8 }));
}

TEST_F(test_concurrent, copy_shares_resource_and_mutex)
{
	numbers_owner original;
	auto copy = original;

	copy.exclusive()->emplace_back(1);

	ASSERT_EQ(original.concurrent().get(), std::vector<int>{ 1 });
	ASSERT_EQ(original.get_mutex(), copy.get_mutex());
}

TEST_F(test_concurrent, move_of_owner_leaves_source_sharing_resource_and_mutex)
{
	numbers_owner source(std::vector<int>{ 1, 2, 3 });

	const numbers_owner target(std::move(source));

	ASSERT_EQ(source.concurrent().get(), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(source.get_mutex(), target.get_mutex());
}

TEST_F(test_concurrent, move_assignment_of_owner_leaves_source_sharing_resource_and_mutex)
{
	numbers_owner source(std::vector<int>{ 1, 2, 3 });
	numbers_owner target;

	target = std::move(source);

	ASSERT_EQ(source.concurrent().get(), (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(source.get_mutex(), target.get_mutex());
}

TEST_F(test_concurrent, in_place_owner_builds_resource_from_arguments)
{
	const numbers_owner owner(std::in_place, size_t{ 3 }, 7);

	ASSERT_EQ(owner.concurrent().get(), (std::vector<int>{ 7, 7, 7 }));
}

TEST_F(test_concurrent, in_place_owner_holds_resource_that_cannot_be_moved)
{
	const concurrent::resource_owner<std::atomic<int>> owner(std::in_place, 5);

	ASSERT_EQ(owner.concurrent()->load(), 5);
}

TEST_F(test_concurrent, set_reaches_every_copy)
{
	numbers_owner original;
	auto copy = original;

	original.exclusive().set(std::vector<int>{ 1, 2, 3 });

	ASSERT_EQ(copy.concurrent().get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, copy_keeps_resource_after_original_is_destroyed)
{
	numbers_owner copy;

	{
		numbers_owner original(std::vector<int>{ 1, 2, 3 });
		copy = original;
	}

	ASSERT_EQ(copy.concurrent().get(), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_concurrent, exclusive_holders_serialize_writers)
{
	concurrent::resource_owner<int> counter;
	auto increment = [&counter]()
	{
		for (int round = 0; round < increments_per_writer; round++)
			counter.exclusive().get()++;
	};

	{
		std::thread first_writer(increment);
		std::thread second_writer(increment);
		first_writer.join();
		second_writer.join();
	}

	ASSERT_EQ(counter.concurrent().get(), 2 * increments_per_writer);
}

TEST_F(test_concurrent, concurrent_holders_read_at_same_time)
{
	numbers_owner owner(std::vector<int>{ 1, 2, 3 });
	auto scope = owner.concurrent();

	auto other_reader = std::async(std::launch::async, [&owner]()
		{
			return owner.concurrent().size();
		});
	const bool read_while_shared = finishes_in_time(other_reader);
	scope.unlock();

	ASSERT_TRUE(read_while_shared);
	ASSERT_EQ(other_reader.get(), size_t{ 3 });
}

TEST_F(test_concurrent, wait_of_exclusive_holder_sees_change_made_by_another_thread)
{
	numbers_owner owner;
	std::condition_variable_any condition;
	auto scope = owner.exclusive();
	auto writer = std::async(std::launch::async, [&]()
		{
			owner.exclusive()->emplace_back(1);
			condition.notify_all();
		});

	scope.wait(condition, [&scope]()
		{
			return !scope->empty();
		});

	ASSERT_EQ(scope.get(), std::vector<int>{ 1 });
}

TEST_F(test_concurrent, wait_of_concurrent_holder_sees_change_made_by_another_thread)
{
	numbers_owner owner;
	std::condition_variable_any condition;
	auto scope = owner.concurrent();
	auto writer = std::async(std::launch::async, [&]()
		{
			owner.exclusive()->emplace_back(1);
			condition.notify_all();
		});

	scope.wait(condition, [&scope]()
		{
			return !scope->empty();
		});

	ASSERT_EQ(scope.get(), std::vector<int>{ 1 });
}

TEST_F(test_concurrent, exclusive_holder_is_recorded_with_resource_type)
{
	tracked_numbers_owner owner;

	auto scope = owner.exclusive();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
	ASSERT_EQ(details->MutexType, std::type_index(typeid(std::shared_mutex)));
}

TEST_F(test_concurrent, concurrent_holder_is_recorded_with_resource_type)
{
	tracked_numbers_owner owner;

	auto scope = owner.concurrent();

	const auto recorded = owner.get_concurrent_lock_details();
	ASSERT_EQ(recorded.size(), size_t{ 1 });
	ASSERT_EQ(recorded.begin()->second.ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
}

TEST_F(test_concurrent, details_restored_after_wait_keep_resource_type)
{
	tracked_numbers_owner owner;
	std::condition_variable_any condition;
	auto scope = owner.exclusive();

	scope.wait(condition, []()
		{
			return true;
		});

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
}

TEST_F(test_concurrent, runtime_owner_records_nothing_while_tracking_is_disabled)
{
	runtime_numbers_owner owner;

	auto scope = owner.exclusive();

	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_concurrent, runtime_owner_records_no_concurrent_holder_while_tracking_is_disabled)
{
	runtime_numbers_owner owner;

	auto scope = owner.concurrent();

	ASSERT_TRUE(owner.get_concurrent_lock_details().empty());
}

TEST_F(test_concurrent, exclusive_holder_built_with_location_is_recorded_while_runtime_tracking_is_disabled)
{
	runtime_numbers_owner owner;

	concurrent::exclusive_resource_holder<std::vector<int>, lock_tracking_runtime> scope(owner, std::source_location::current());

	ASSERT_TRUE(owner.get_exclusive_lock_details().has_value());
}

TEST_F(test_concurrent, concurrent_holder_built_with_location_is_recorded_while_runtime_tracking_is_disabled)
{
	runtime_numbers_owner owner;

	concurrent::concurrent_resource_holder<std::vector<int>, lock_tracking_runtime> scope(owner, std::source_location::current());

	ASSERT_EQ(owner.get_concurrent_lock_details().size(), size_t{ 1 });
}

TEST_F(test_concurrent, runtime_owner_records_exclusive_holder_once_tracking_is_enabled)
{
	runtime_numbers_owner owner;
	lock_tracking_runtime::enable_tracking();

	auto scope = owner.exclusive();

	const auto details = owner.get_exclusive_lock_details();
	ASSERT_TRUE(details.has_value());
	ASSERT_EQ(details->ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
}

TEST_F(test_concurrent, runtime_owner_records_concurrent_holder_once_tracking_is_enabled)
{
	runtime_numbers_owner owner;
	lock_tracking_runtime::enable_tracking();

	auto scope = owner.concurrent();

	const auto recorded = owner.get_concurrent_lock_details();
	ASSERT_EQ(recorded.size(), size_t{ 1 });
	ASSERT_EQ(recorded.begin()->second.ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
}

TEST_F(test_concurrent, callback_gets_resource_type_of_locked_owner)
{
	std::optional<lock_information> logged;
	tracked_numbers_owner owner;
	lock_tracking_enabled::set_logging_callback(
		[&logged](const lock_information& information, const void*)
		{
			if (!logged.has_value())
				logged = information;
		});

	auto scope = owner.exclusive();

	ASSERT_TRUE(logged.has_value());
	ASSERT_EQ(logged->ResourceType, std::optional(std::type_index(typeid(std::vector<int>))));
}

TEST_F(test_concurrent, destroyed_copy_does_not_wait_for_holder_of_original)
{
	tracked_numbers_owner owner;
	auto scope = owner.exclusive();
	auto copy_destroyed = std::async(std::launch::async, [&owner]()
		{
			const auto copy = owner;
		});

	const bool destroyed_while_locked = finishes_in_time(copy_destroyed);
	scope.unlock();

	ASSERT_TRUE(destroyed_while_locked);
}

TEST_F(test_concurrent, last_owner_waits_for_holder_before_releasing_resource)
{
	std::promise<void> released;
	auto released_future = released.get_future();
	std::future<void> destroyed;
	auto owner = std::make_unique<concurrent::resource_owner_debug<release_probe>>();
	auto scope = owner->exclusive();
	scope->released = &released;

	destroyed = std::async(std::launch::async, [last_owner = std::move(owner)]() mutable
		{
			last_owner.reset();
		});

	ASSERT_EQ(released_future.wait_for(50ms), std::future_status::timeout);
	scope.unlock();
	ASSERT_EQ(released_future.wait_for(wait_timeout), std::future_status::ready);
}

TEST_F(test_concurrent, aliases_wrap_standard_containers)
{
	static_assert(std::is_same_v<concurrent::list<int>, concurrent::resource_owner<std::list<int>>>);
	static_assert(std::is_same_v<concurrent::deque<int>, concurrent::resource_owner<std::deque<int>>>);
	static_assert(std::is_same_v<concurrent::queue<int>, concurrent::resource_owner<std::queue<int>>>);
	static_assert(std::is_same_v<concurrent::stack<int>, concurrent::resource_owner<std::stack<int>>>);
	static_assert(std::is_same_v<concurrent::array<int, 4>, concurrent::resource_owner<std::array<int, 4>>>);
	static_assert(std::is_same_v<concurrent::vector<int>, concurrent::resource_owner<std::vector<int>>>);
	static_assert(std::is_same_v<concurrent::set<int>, concurrent::resource_owner<std::set<int>>>);
	static_assert(std::is_same_v<concurrent::map<int, int>, concurrent::resource_owner<std::map<int, int>>>);
	static_assert(std::is_same_v<concurrent::multiset<int>, concurrent::resource_owner<std::multiset<int>>>);
	static_assert(std::is_same_v<concurrent::multimap<int, int>, concurrent::resource_owner<std::multimap<int, int>>>);
	static_assert(std::is_same_v<concurrent::unordered_set<int>, concurrent::resource_owner<std::unordered_set<int>>>);
	static_assert(std::is_same_v<concurrent::unordered_map<int, int>, concurrent::resource_owner<std::unordered_map<int, int>>>);
	static_assert(std::is_same_v<concurrent::unordered_multiset<int>, concurrent::resource_owner<std::unordered_multiset<int>>>);
	static_assert(std::is_same_v<concurrent::unordered_multimap<int, int>, concurrent::resource_owner<std::unordered_multimap<int, int>>>);
	static_assert(std::is_same_v<concurrent::functor<int()>, concurrent::resource_owner<std::function<int()>>>);
}

TEST_F(test_concurrent, resource_owner_alias_follows_build_configuration)
{
#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
	static_assert(std::is_same_v<concurrent::resource_owner<int>, concurrent::resource_owner_runtime<int>>);
#elif defined(NDEBUG) || defined(SYNCHRONIZATION_NO_TRACKING)
	static_assert(std::is_same_v<concurrent::resource_owner<int>, concurrent::resource_owner_release<int>>);
#else
	static_assert(std::is_same_v<concurrent::resource_owner<int>, concurrent::resource_owner_debug<int>>);
#endif
}

TEST_F(test_concurrent, locking_may_throw)
{
	using owner_type = concurrent::resource_owner_release<int>;

	static_assert(!noexcept(std::declval<owner_type&>().exclusive()));
	static_assert(!noexcept(std::declval<const owner_type&>().concurrent()));
	static_assert(!std::is_nothrow_constructible_v<owner_type, int>);
}

#if defined(JANECEKVIT_TEST_HOLDER_REFERENCE_OUTLIVES_LOCK)
TEST_F(test_concurrent, holder_reference_outliving_lock_is_reported)
{
	concurrent::vector<int> container;
	const std::vector<int>& unlocked = container.concurrent();

	ASSERT_TRUE(unlocked.empty());
}
#endif

TEST_F(test_concurrent, holder_outlives_copy_of_owner_it_came_from)
{
	concurrent::resource_owner_debug<std::string> owner(std::string("value"));
	auto copy = std::make_unique<concurrent::resource_owner_debug<std::string>>(owner);
	auto holder = copy->exclusive();
	copy.reset();

	holder.get() += " changed";
	const auto held = owner.get_exclusive_lock_details().has_value();
	holder.unlock();

	ASSERT_TRUE(held);
	ASSERT_FALSE(owner.get_exclusive_lock_details().has_value());
	ASSERT_EQ(owner.concurrent().get(), "value changed");
}

TEST_F(test_concurrent, set_needs_constructor_and_assignment)
{
	static_assert(!can_set<const int, int>);
	static_assert(can_set<std::string, const char*>);
	static_assert(can_set<std::unique_ptr<int>, std::unique_ptr<int>>);
	static_assert(!can_set<std::unique_ptr<int>, std::unique_ptr<int>&>);
}

TEST_F(test_concurrent, value_read_by_index_may_outlive_holder)
{
	concurrent::resource_owner<doubled_index> owner;

	const auto& from_concurrent = owner.concurrent()[2];
	const auto& from_exclusive = owner.exclusive()[3];

	ASSERT_EQ(from_concurrent, 4);
	ASSERT_EQ(from_exclusive, 6);
}

TEST_F(test_concurrent, owner_takes_only_resource_that_can_be_moved)
{
	static_assert(!std::is_constructible_v<concurrent::resource_owner<std::mutex>, std::mutex>);
	static_assert(std::is_constructible_v<concurrent::resource_owner<std::mutex>, std::in_place_t>);
	static_assert(std::is_constructible_v<concurrent::resource_owner<std::string>, std::string>);
}

} // namespace
} // namespace framework_tests
