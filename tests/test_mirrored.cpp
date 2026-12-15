#include "janecekvit/synchronization/mirrored.h"
#include "janecekvit/utility/finally.h"

#include <array>
#include <atomic>
#include <chrono>
#include <future>
#include <gtest/gtest.h>
#include <latch>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit::synchronization;

namespace framework_tests
{
namespace
{
constexpr std::chrono::seconds wait_timeout(10);

std::vector<int> copy_numbers(const mirrored::resource_owner<std::vector<int>>& owner)
{
	return owner.read([](const std::vector<int>& numbers)
		{
			return numbers;
		});
}

class assignment_switch_value
{
public:
	assignment_switch_value(int initial_value, const bool& assignment_fails)
		: value(initial_value)
		, _assignment_fails(&assignment_fails)
	{
	}

	assignment_switch_value(const assignment_switch_value&) = default;
	assignment_switch_value(assignment_switch_value&&) = default;
	assignment_switch_value& operator=(assignment_switch_value&&) = default;
	~assignment_switch_value() = default;

	assignment_switch_value& operator=(const assignment_switch_value& other)
	{
		if (*_assignment_fails)
			throw std::runtime_error("assignment failed");

		value = other.value;
		_assignment_fails = other._assignment_fails;
		return *this;
	}

	int value = 0;

private:
	const bool* _assignment_fails = nullptr;
};

class test_mirrored : public ::testing::Test
{
};

TEST_F(test_mirrored, read_returns_callable_result)
{
	mirrored::resource_owner<std::vector<int>> owner(std::vector<int>{ 1, 2, 3 });

	const auto size = owner.read([](const std::vector<int>& numbers)
		{
			return numbers.size();
		});

	ASSERT_EQ(size, 3u);
}

TEST_F(test_mirrored, read_returns_reference_result_as_copy)
{
	using owner_type = mirrored::resource_owner<std::vector<int>>;
	using read_result = decltype(std::declval<const owner_type&>().read([](const std::vector<int>& numbers) -> const std::vector<int>&
		{
			return numbers;
		}));

	constexpr bool returns_copy = std::is_same_v<read_result, std::vector<int>>;
	ASSERT_TRUE(returns_copy);
}

TEST_F(test_mirrored, update_runs_callable_twice)
{
	mirrored::resource_owner<int> owner(0);
	int invocations = 0;

	owner.update([&invocations](int& value)
		{
			invocations++;
			value++;
		});

	ASSERT_EQ(invocations, 2);
}

TEST_F(test_mirrored, update_keeps_both_instances_equal)
{
	mirrored::resource_owner<std::vector<int>> owner;

	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(1);
		});
	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(2);
		});
	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(3);
		});

	ASSERT_EQ(copy_numbers(owner), (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_mirrored, throwing_first_run_publishes_nothing)
{
	mirrored::resource_owner<std::vector<int>> owner(std::vector<int>{ 1, 2 });

	ASSERT_THROW(owner.update([](std::vector<int>& numbers)
					 {
						 numbers.emplace_back(3);
						 throw std::runtime_error("rejected");
					 }),
		std::runtime_error);

	ASSERT_EQ(copy_numbers(owner), (std::vector<int>{ 1, 2 }));
	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(4);
		});
	ASSERT_EQ(copy_numbers(owner), (std::vector<int>{ 1, 2, 4 }));
}

TEST_F(test_mirrored, throwing_second_run_keeps_change_published)
{
	mirrored::resource_owner<std::vector<int>> owner(std::vector<int>{ 1, 2 });
	int invocations = 0;

	ASSERT_THROW(owner.update([&invocations](std::vector<int>& numbers)
					 {
						 if (++invocations == 2)
							 throw std::runtime_error("out of resources");
						 numbers.emplace_back(3);
					 }),
		std::runtime_error);

	ASSERT_EQ(copy_numbers(owner), (std::vector<int>{ 1, 2, 3 }));
	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(4);
		});
	ASSERT_EQ(copy_numbers(owner), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_mirrored, failed_resynchronization_is_repaired_by_next_update)
{
	bool assignment_fails = false;
	mirrored::resource_owner<assignment_switch_value> owner(assignment_switch_value(1, assignment_fails));

	assignment_fails = true;
	ASSERT_THROW(owner.update([](assignment_switch_value& resource)
					 {
						 resource.value = 99;
						 throw std::runtime_error("rejected");
					 }),
		std::runtime_error);
	assignment_fails = false;

	owner.update([](assignment_switch_value& resource)
		{
			resource.value += 10;
		});
	ASSERT_EQ(owner.read([](const assignment_switch_value& resource)
				  {
					  return resource.value;
				  }),
		11);
}

TEST_F(test_mirrored, throwing_read_releases_its_instance)
{
	mirrored::resource_owner<int> owner(1);

	ASSERT_THROW(std::ignore = owner.read([](const int&) -> int
					 {
						 throw std::runtime_error("reader failed");
					 }),
		std::runtime_error);

	auto writer_result = std::async(std::launch::async, [&owner]()
		{
			owner.update([](int& value)
				{
					value = 2;
				});
		});
	ASSERT_EQ(writer_result.wait_for(wait_timeout), std::future_status::ready);
	ASSERT_EQ(owner.read([](const int& value)
				  {
					  return value;
				  }),
		2);
}

TEST_F(test_mirrored, reader_proceeds_while_writer_is_inside_update)
{
	mirrored::resource_owner<int> owner(1);
	std::promise<void> writer_entered;
	auto writer_entered_future = writer_entered.get_future();
	std::latch release_writer(1);
	bool first_run = true;

	std::jthread writer_thread([&]()
		{
			owner.update([&](int& value)
				{
					value = 2;
					if (std::exchange(first_run, false))
					{
						writer_entered.set_value();
						release_writer.wait();
					}
				});
		});
	std::future<int> reader_result;
	auto release_guard = janecekvit::utility::make_finally([&]()
		{
			release_writer.count_down();
		});

	ASSERT_EQ(writer_entered_future.wait_for(wait_timeout), std::future_status::ready);
	reader_result = std::async(std::launch::async, [&owner]()
		{
			return owner.read([](const int& value)
				{
					return value;
				});
		});
	ASSERT_EQ(reader_result.wait_for(wait_timeout), std::future_status::ready);
	ASSERT_EQ(reader_result.get(), 1);
}

TEST_F(test_mirrored, second_run_waits_for_running_read)
{
	mirrored::resource_owner<int> owner(1);
	std::atomic<bool> reader_inside = false;
	std::atomic<bool> second_run_overlapped_read = false;
	std::promise<void> reader_entered;
	auto reader_entered_future = reader_entered.get_future();
	std::promise<void> first_run_done;
	auto first_run_done_future = first_run_done.get_future();
	std::latch release_reader(1);
	int invocations = 0;
	std::future<void> writer_result;

	std::jthread reader_thread([&]()
		{
			std::ignore = owner.read([&](const int& value)
				{
					reader_inside = true;
					reader_entered.set_value();
					release_reader.wait();
					reader_inside = false;
					return value;
				});
		});
	{
		auto release_guard = janecekvit::utility::make_finally([&]()
			{
				release_reader.count_down();
			});
		ASSERT_EQ(reader_entered_future.wait_for(wait_timeout), std::future_status::ready);

		writer_result = std::async(std::launch::async, [&]()
			{
				owner.update([&](int& value)
					{
						value = 2;
						if (++invocations == 1)
							first_run_done.set_value();
						else if (reader_inside)
							second_run_overlapped_read = true;
					});
			});
		ASSERT_EQ(first_run_done_future.wait_for(wait_timeout), std::future_status::ready);
	}

	ASSERT_EQ(writer_result.wait_for(wait_timeout), std::future_status::ready);
	ASSERT_FALSE(second_run_overlapped_read);
}

TEST_F(test_mirrored, array_alias_takes_element_type_and_size)
{
	mirrored::array<int, 3> owner(std::array<int, 3>{ 1, 2, 3 });

	owner.update([](std::array<int, 3>& numbers)
		{
			numbers[1] = 20;
		});

	ASSERT_EQ(owner.read([](const std::array<int, 3>& numbers)
				  {
					  return numbers[0] + numbers[1] + numbers[2];
				  }),
		24);
}

TEST_F(test_mirrored, update_of_another_owner_inside_read_is_allowed)
{
	mirrored::resource_owner<int> source(5);
	mirrored::resource_owner<int> target(0);

	std::ignore = source.read([&target](const int& value)
		{
			target.update([value](int& copied)
				{
					copied = value;
				});
			return value;
		});

	ASSERT_EQ(target.read([](const int& value)
				  {
					  return value;
				  }),
		5);
}

#if !defined(NDEBUG)
TEST_F(test_mirrored, update_inside_read_of_same_owner_throws_in_debug)
{
	mirrored::resource_owner<int> owner(1);

	ASSERT_THROW(std::ignore = owner.read([&owner](const int& value)
					 {
						 owner.update([](int& changed)
							 {
								 changed = 2;
							 });
						 return value;
					 }),
		std::logic_error);

	owner.update([](int& value)
		{
			value = 3;
		});
	ASSERT_EQ(owner.read([](const int& value)
				  {
					  return value;
				  }),
		3);
}

TEST_F(test_mirrored, update_inside_update_of_same_owner_throws_in_debug)
{
	mirrored::resource_owner<int> owner(1);

	ASSERT_THROW(owner.update([&owner](int& value)
					 {
						 value = 2;
						 owner.update([](int& nested)
							 {
								 nested = 3;
							 });
					 }),
		std::logic_error);

	ASSERT_EQ(owner.read([](const int& value)
				  {
					  return value;
				  }),
		1);
	owner.update([](int& value)
		{
			value = 4;
		});
	ASSERT_EQ(owner.read([](const int& value)
				  {
					  return value;
				  }),
		4);
}
#endif

TEST_F(test_mirrored, concurrent_updates_keep_every_increment_and_reads_never_tear)
{
	constexpr int writer_count = 4;
	constexpr int reader_count = 4;
	constexpr int increments_per_writer = 2000;

	mirrored::resource_owner<std::pair<int, int>> owner(std::pair<int, int>{ 0, 0 });
	std::atomic<bool> writers_done = false;
	std::atomic<int> torn_reads = 0;
	std::latch start_gate(writer_count + reader_count);
	{
		std::vector<std::jthread> readers;
		readers.reserve(reader_count);
		for (int reader_index = 0; reader_index < reader_count; reader_index++)
		{
			readers.emplace_back([&]()
				{
					start_gate.arrive_and_wait();
					while (!writers_done)
					{
						const bool consistent = owner.read([](const std::pair<int, int>& counters)
							{
								return counters.first == counters.second;
							});
						if (!consistent)
							torn_reads++;
					}
				});
		}

		std::vector<std::jthread> writers;
		writers.reserve(writer_count);
		for (int writer_index = 0; writer_index < writer_count; writer_index++)
		{
			writers.emplace_back([&]()
				{
					start_gate.arrive_and_wait();
					for (int increment = 0; increment < increments_per_writer; increment++)
						owner.update([](std::pair<int, int>& counters)
							{
								counters.first++;
								counters.second++;
							});
				});
		}

		writers.clear();
		writers_done = true;
	}

	const auto totals = owner.read([](const std::pair<int, int>& counters)
		{
			return counters;
		});
	const int torn_read_count = torn_reads;
	ASSERT_EQ(torn_read_count, 0);
	ASSERT_EQ(totals.first, writer_count * increments_per_writer);
	ASSERT_EQ(totals.second, writer_count * increments_per_writer);
}

TEST_F(test_mirrored, sleeping_writer_is_woken_by_leaving_reader)
{
	mirrored::resource_owner<int> owner(1);
	std::promise<void> reader_entered;
	auto reader_entered_future = reader_entered.get_future();
	std::latch release_reader(1);
	std::future<void> writer_result;
	std::future_status status_during_read = std::future_status::ready;

	std::jthread reader_thread([&]()
		{
			std::ignore = owner.read([&](const int& value)
				{
					reader_entered.set_value();
					release_reader.wait();
					return value;
				});
		});
	{
		auto release_guard = janecekvit::utility::make_finally([&]()
			{
				release_reader.count_down();
			});
		ASSERT_EQ(reader_entered_future.wait_for(wait_timeout), std::future_status::ready);

		writer_result = std::async(std::launch::async, [&]()
			{
				owner.update([](int& value)
					{
						value = 2;
					});
			});
		status_during_read = writer_result.wait_for(std::chrono::milliseconds(100));
	}

	ASSERT_EQ(status_during_read, std::future_status::timeout);
	ASSERT_EQ(writer_result.wait_for(wait_timeout), std::future_status::ready);
}

} // namespace
} // namespace framework_tests
