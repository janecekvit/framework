#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include <chrono>
#include <condition_variable>
#include <future>
#include <gtest/gtest.h>
#include <mutex>
#include <optional>

using namespace janecekvit;
using namespace std::chrono_literals;

namespace framework_tests
{

namespace
{
enum class test_state
{
	exit,
	ack
};

class test_wait_for_multiple_signals : public ::testing::Test
{
protected:
	std::mutex _condition_mutex;
};

TEST_F(test_wait_for_multiple_signals, condition_variable_simple_wait)
{
	synchronization::wait_for_multiple_signals<test_state, std::condition_variable> signals;
	signals.signalize(test_state::ack);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait(lock);
		ASSERT_EQ(test_state::ack, status);
	}

	signals.signalize(test_state::exit);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait(lock, []
			{
				return true;
			});

		ASSERT_EQ(test_state::exit, status);
	}
}

TEST_F(test_wait_for_multiple_signals, semaphore_simple_wait)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	auto status = signals.wait();
	ASSERT_EQ(test_state::ack, status);

	signals.signalize(test_state::exit);
	status = signals.wait([]
		{
			return true;
		});

	ASSERT_EQ(test_state::exit, status);
}

TEST_F(test_wait_for_multiple_signals, condition_variable_wait_for)
{
	synchronization::wait_for_multiple_signals<test_state, std::condition_variable> signals;
	signals.signalize(test_state::ack);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait_for(lock, 100ms);
		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::ack, status.value());
	}

	signals.signalize(test_state::exit);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait_for(lock, 100ms, []
			{
				return true;
			});

		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::exit, status.value());
	}
}

TEST_F(test_wait_for_multiple_signals, semaphore_wait_for)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	{
		const auto status = signals.wait_for(100ms);
		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::ack, status.value());
	}

	signals.signalize(test_state::exit);
	{
		const auto status = signals.wait_for(100ms, []
			{
				return true;
			});

		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::exit, status.value());
	}
}

TEST_F(test_wait_for_multiple_signals, condition_variable_wait_until)
{
	synchronization::wait_for_multiple_signals<test_state, std::condition_variable> signals;
	signals.signalize(test_state::ack);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait_until(lock, std::chrono::steady_clock::now());
		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::ack, status.value());
	}

	signals.signalize(test_state::exit);
	{
		std::unique_lock lock(_condition_mutex);
		const auto status = signals.wait_until(lock, std::chrono::steady_clock::now(), []
			{
				return true;
			});

		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::exit, status.value());
	}
}

TEST_F(test_wait_for_multiple_signals, semaphore_wait_until)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	{
		const auto status = signals.wait_until(std::chrono::steady_clock::now());
		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::ack, status.value());
	}

	signals.signalize(test_state::exit);
	{
		const auto status = signals.wait_until(std::chrono::steady_clock::now(), []
			{
				return true;
			});

		ASSERT_TRUE(status.has_value());
		ASSERT_EQ(test_state::exit, status.value());
	}
}

TEST_F(test_wait_for_multiple_signals, earlier_state_stays_signaled_after_another)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());
	const auto third = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
	ASSERT_EQ(third, std::optional<test_state>());
}

TEST_F(test_wait_for_multiple_signals, lowest_signaled_state_is_returned_first)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	signals.signalize(test_state::exit);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
}

TEST_F(test_wait_for_multiple_signals, condition_variable_keeps_every_signaled_state)
{
	synchronization::wait_for_multiple_signals<test_state, std::condition_variable> signals;
	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	std::unique_lock lock(_condition_mutex);
	const auto first = signals.wait_until(lock, std::chrono::steady_clock::now());
	const auto second = signals.wait_until(lock, std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
}

TEST_F(test_wait_for_multiple_signals, repeated_state_is_signaled_once)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	signals.signalize(test_state::ack);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::ack));
	ASSERT_EQ(second, std::optional<test_state>());
}

TEST_F(test_wait_for_multiple_signals, predicate_ends_wait_with_last_signalized_state)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	signals.signalize(test_state::ack);
	const auto signaled = signals.wait();

	const auto ended_by_predicate = signals.wait([]
		{
			return true;
		});

	ASSERT_EQ(signaled, test_state::ack);
	ASSERT_EQ(ended_by_predicate, test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, semaphore_releases_waiter_for_each_signaled_state)
{
	synchronization::wait_for_multiple_signals<test_state> signals;
	auto wait_for_state = [&signals]
	{
		return signals.wait_for(10s);
	};
	auto first_waiter = std::async(std::launch::async, wait_for_state);
	auto second_waiter = std::async(std::launch::async, wait_for_state);

	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);
	const auto first = first_waiter.get();
	const auto second = second_waiter.get();

	ASSERT_NE(first, std::optional<test_state>());
	ASSERT_NE(second, std::optional<test_state>());
	ASSERT_NE(first, second);
}

TEST_F(test_wait_for_multiple_signals, condition_variable_releases_waiter_for_each_signaled_state)
{
	synchronization::wait_for_multiple_signals<test_state, std::condition_variable> signals;
	auto wait_for_state = [this, &signals]
	{
		std::unique_lock lock(_condition_mutex);
		return signals.wait_for(lock, 10s);
	};
	auto first_waiter = std::async(std::launch::async, wait_for_state);
	auto second_waiter = std::async(std::launch::async, wait_for_state);

	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);
	const auto first = first_waiter.get();
	const auto second = second_waiter.get();

	ASSERT_NE(first, std::optional<test_state>());
	ASSERT_NE(second, std::optional<test_state>());
	ASSERT_NE(first, second);
}
} // namespace
} // namespace framework_tests
