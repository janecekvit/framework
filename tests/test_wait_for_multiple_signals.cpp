#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include <chrono>
#include <condition_variable>
#include <gtest/gtest.h>
#include <mutex>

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
} // namespace

class test_wait_for_multiple_signals : public ::testing::Test
{
protected:
	std::mutex _condition_mutex;
};

TEST_F(test_wait_for_multiple_signals, ConditionVariableSimpleWait)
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

TEST_F(test_wait_for_multiple_signals, SemaphoreSimpleWait)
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

TEST_F(test_wait_for_multiple_signals, ConditionVariableWaitFor)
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

TEST_F(test_wait_for_multiple_signals, SemaphoreWaitFor)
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

TEST_F(test_wait_for_multiple_signals, ConditionVariableWaitUntil)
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

TEST_F(test_wait_for_multiple_signals, SemaphoreWaitUntil)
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

} // namespace framework_tests
