#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <future>
#include <gtest/gtest.h>
#include <latch>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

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

using semaphore_signals = synchronization::wait_for_multiple_signals<test_state>;
using condition_signals = synchronization::wait_for_multiple_signals<test_state, std::condition_variable>;

constexpr auto wait_timeout = 10s;
constexpr auto waiter_patience = 60s;

template <class _Result>
[[nodiscard]] bool finishes_in_time(const std::future<_Result>& task)
{
	return task.wait_for(wait_timeout) == std::future_status::ready;
}

class announcing_predicate
{
public:
	explicit announcing_predicate(std::latch& waiting) noexcept
		: _waiting(&waiting)
	{
	}

	bool operator()()
	{
		if (!std::exchange(_announced, true))
			_waiting->count_down();

		return false;
	}

private:
	std::latch* _waiting = nullptr;
	bool _announced = false;
};

struct lvalue_only_predicate
{
	bool operator()() &
	{
		return true;
	}
};

class test_wait_for_multiple_signals : public ::testing::Test
{
protected:
	std::mutex _condition_mutex;
};

TEST_F(test_wait_for_multiple_signals, semaphore_wait_returns_signaled_state)
{
	semaphore_signals signals;
	signals.signalize(test_state::ack);

	ASSERT_EQ(signals.wait(), test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, condition_wait_returns_signaled_state)
{
	condition_signals signals;
	std::unique_lock lock(_condition_mutex);
	signals.signalize(test_state::ack);

	ASSERT_EQ(signals.wait(lock), test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, semaphore_wait_is_released_by_state_signaled_during_wait)
{
	semaphore_signals signals;
	std::latch waiting(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			return signals.wait(announcing_predicate(waiting));
		});
	waiting.wait();

	signals.signalize(test_state::ack);

	ASSERT_TRUE(finishes_in_time(waiter));
	ASSERT_EQ(waiter.get(), test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, condition_wait_is_released_by_state_signaled_during_wait)
{
	condition_signals signals;
	std::latch waiting(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			return signals.wait(lock, announcing_predicate(waiting));
		});
	waiting.wait();

	signals.signalize(test_state::ack);

	ASSERT_TRUE(finishes_in_time(waiter));
	ASSERT_EQ(waiter.get(), test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, semaphore_wait_for_returns_signaled_state)
{
	semaphore_signals signals;
	signals.signalize(test_state::ack);

	ASSERT_EQ(signals.wait_for(wait_timeout), std::optional(test_state::ack));
}

TEST_F(test_wait_for_multiple_signals, condition_wait_for_returns_signaled_state)
{
	condition_signals signals;
	std::unique_lock lock(_condition_mutex);
	signals.signalize(test_state::ack);

	ASSERT_EQ(signals.wait_for(lock, wait_timeout), std::optional(test_state::ack));
}

TEST_F(test_wait_for_multiple_signals, semaphore_wait_for_without_signaled_state_times_out)
{
	semaphore_signals signals;

	ASSERT_EQ(signals.wait_for(0ms), std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, condition_wait_for_without_signaled_state_times_out)
{
	condition_signals signals;
	std::unique_lock lock(_condition_mutex);

	ASSERT_EQ(signals.wait_for(lock, 0ms), std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, earlier_state_stays_signaled_after_another)
{
	semaphore_signals signals;
	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());
	const auto third = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
	ASSERT_EQ(third, std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, condition_wait_keeps_every_signaled_state)
{
	condition_signals signals;
	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	std::unique_lock lock(_condition_mutex);
	const auto first = signals.wait_until(lock, std::chrono::steady_clock::now());
	const auto second = signals.wait_until(lock, std::chrono::steady_clock::now());
	const auto third = signals.wait_until(lock, std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
	ASSERT_EQ(third, std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, lowest_signaled_state_is_returned_first)
{
	semaphore_signals signals;
	signals.signalize(test_state::ack);
	signals.signalize(test_state::exit);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::exit));
	ASSERT_EQ(second, std::optional(test_state::ack));
}

TEST_F(test_wait_for_multiple_signals, repeated_state_is_signaled_once)
{
	semaphore_signals signals;
	signals.signalize(test_state::ack);
	signals.signalize(test_state::ack);

	const auto first = signals.wait_until(std::chrono::steady_clock::now());
	const auto second = signals.wait_until(std::chrono::steady_clock::now());

	ASSERT_EQ(first, std::optional(test_state::ack));
	ASSERT_EQ(second, std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, semaphore_predicate_ends_wait_with_last_signalized_state)
{
	semaphore_signals signals;
	signals.signalize(test_state::ack);
	const auto signaled = signals.wait();

	const auto ended_by_predicate = signals.wait([]
		{
			return true;
		});

	ASSERT_EQ(signaled, test_state::ack);
	ASSERT_EQ(ended_by_predicate, test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, condition_predicate_ends_wait_with_last_signalized_state)
{
	condition_signals signals;
	std::unique_lock lock(_condition_mutex);
	signals.signalize(test_state::ack);
	const auto signaled = signals.wait(lock);

	const auto ended_by_predicate = signals.wait(lock, []
		{
			return true;
		});

	ASSERT_EQ(signaled, test_state::ack);
	ASSERT_EQ(ended_by_predicate, test_state::ack);
}

TEST_F(test_wait_for_multiple_signals, semaphore_true_predicate_ends_timed_wait_without_signaled_state)
{
	semaphore_signals signals;

	const auto ended_by_predicate = signals.wait_for(1s, []
		{
			return true;
		});

	ASSERT_NE(ended_by_predicate, std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, condition_true_predicate_ends_timed_wait_without_signaled_state)
{
	condition_signals signals;
	std::unique_lock lock(_condition_mutex);

	const auto ended_by_predicate = signals.wait_for(lock, 1s, []
		{
			return true;
		});

	ASSERT_NE(ended_by_predicate, std::nullopt);
}

TEST_F(test_wait_for_multiple_signals, semaphore_releases_waiter_for_each_signaled_state)
{
	semaphore_signals signals;
	std::latch waiting(2);
	auto wait_for_state = [&]
	{
		return signals.wait_for(waiter_patience, announcing_predicate(waiting));
	};
	auto first_waiter = std::async(std::launch::async, wait_for_state);
	auto second_waiter = std::async(std::launch::async, wait_for_state);
	waiting.wait();

	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	ASSERT_TRUE(finishes_in_time(first_waiter));
	ASSERT_TRUE(finishes_in_time(second_waiter));
	const auto first = first_waiter.get();
	const auto second = second_waiter.get();
	ASSERT_NE(first, std::nullopt);
	ASSERT_NE(second, std::nullopt);
	ASSERT_NE(first, second);
}

TEST_F(test_wait_for_multiple_signals, condition_releases_waiter_for_each_signaled_state)
{
	condition_signals signals;
	std::latch waiting(2);
	auto wait_for_state = [&]
	{
		std::unique_lock lock(_condition_mutex);
		return signals.wait_for(lock, waiter_patience, announcing_predicate(waiting));
	};
	auto first_waiter = std::async(std::launch::async, wait_for_state);
	auto second_waiter = std::async(std::launch::async, wait_for_state);
	waiting.wait();

	signals.signalize(test_state::exit);
	signals.signalize(test_state::ack);

	ASSERT_TRUE(finishes_in_time(first_waiter));
	ASSERT_TRUE(finishes_in_time(second_waiter));
	const auto first = first_waiter.get();
	const auto second = second_waiter.get();
	ASSERT_NE(first, std::nullopt);
	ASSERT_NE(second, std::nullopt);
	ASSERT_NE(first, second);
}

TEST_F(test_wait_for_multiple_signals, signals_may_be_destroyed_as_soon_as_wait_returns)
{
	for (int round = 0; round < 20000; round++)
	{
		auto signals = std::make_unique<semaphore_signals>();
		std::latch start(2);
		auto signaler = std::async(std::launch::async, [&start, signaled = signals.get()]()
			{
				start.arrive_and_wait();
				signaled->signalize(test_state::ack);
			});

		start.arrive_and_wait();
		for (std::atomic<int> spin = 0; spin < round % 400; ++spin)
		{
		}
		const auto state = signals->wait();
		signals.reset();
		signaler.get();

		ASSERT_EQ(state, test_state::ack);
	}
}

TEST_F(test_wait_for_multiple_signals, predicate_needs_only_call_through_lvalue)
{
	semaphore_signals signals;

	ASSERT_EQ(signals.wait_for(wait_timeout, lvalue_only_predicate{}), std::optional(test_state{}));
}

} // namespace
} // namespace framework_tests
