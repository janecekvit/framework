#include "janecekvit/synchronization/signal.h"
#include "janecekvit/utility/finally.h"

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <future>
#include <gtest/gtest.h>
#include <latch>
#include <memory>
#include <mutex>
#include <semaphore>
#include <string>
#include <thread>
#include <tuple>
#include <utility>

using namespace janecekvit;
using namespace std::string_literals;
using namespace std::chrono_literals;

namespace framework_tests
{

namespace
{
using semaphore_signal = synchronization::signal<std::binary_semaphore>;
using condition_signal = synchronization::signal<std::condition_variable_any>;
using manual_signal = synchronization::signal<std::condition_variable_any, true>;

constexpr auto wait_timeout = 10s;

template <class _Primitive, bool _ManualReset>
concept signal_exists = requires { typename synchronization::signal<_Primitive, _ManualReset>; };

template <class _Signal>
concept resettable = requires(_Signal& signal) { signal.reset(); };

template <class _Signal>
concept releases_all_waiters = requires(_Signal& signal) { signal.signalize_all(); };

template <class _Result>
[[nodiscard]] bool finishes_in_time(const std::future<_Result>& task)
{
	return task.wait_for(wait_timeout) == std::future_status::ready;
}

template <class _Duration>
[[nodiscard]] bool semaphore_wait_is_released_by_later_signal(const _Duration& duration)
{
	semaphore_signal signal;
	std::latch waiting{ 1 };
	auto waiter = std::async(std::launch::async, [&]()
		{
			bool announced = false;
			return signal.wait_for(duration, [&]()
				{
					if (!std::exchange(announced, true))
						waiting.count_down();

					return false;
				});
		});

	waiting.wait();
	signal.signalize();
	return finishes_in_time(waiter) && waiter.get();
}

template <class _Duration>
[[nodiscard]] bool condition_wait_is_released_by_later_signal(const _Duration& duration)
{
	condition_signal signal;
	std::mutex mutex;
	std::latch waiting{ 1 };
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(mutex);
			bool announced = false;
			return signal.wait_for(lock, duration, [&]()
				{
					if (!std::exchange(announced, true))
						waiting.count_down();

					return false;
				});
		});

	waiting.wait();
	signal.signalize();
	return finishes_in_time(waiter) && waiter.get();
}

template <class _Signal>
[[nodiscard]] bool signalize_racing_with_start_of_wait_releases_waiter(_Signal& signal, std::mutex& mutex)
{
	for (int round = 0; round < 20000; round++)
	{
		auto waiter = std::async(std::launch::async, [&]()
			{
				std::unique_lock lock(mutex);
				signal.wait(lock);
			});

		signal.signalize();
		if (waiter.wait_for(5s) != std::future_status::ready)
		{
			signal.signalize();
			return false;
		}
	}

	return true;
}

template <class _Wait>
[[nodiscard]] ::testing::AssertionResult signalize_all_racing_with_start_of_wait_releases_only_that_wait(_Wait&& wait_for_signal)
{
	constexpr int rounds = 20000;
	constexpr int stopped = rounds + 1;
	condition_signal signal;
	std::mutex mutex;
	std::atomic<int> requested = 0;
	std::atomic<int> completed = 0;
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(mutex);
			for (int round = 1; round <= rounds; round++)
			{
				while (requested < round)
					std::this_thread::yield();

				if (requested == stopped)
					return;

				wait_for_signal(signal, lock);
				completed = round;
			}
		});

	auto result = ::testing::AssertionSuccess();
	for (int round = 1; round <= rounds && result; round++)
	{
		requested = round;
		signal.signalize_all();

		const auto deadline = std::chrono::steady_clock::now() + wait_timeout;
		while (completed < round && std::chrono::steady_clock::now() < deadline)
			std::this_thread::yield();

		if (completed < round)
		{
			signal.signalize();
			result = ::testing::AssertionFailure() << "waiter was not released in round " << round;
		}
		else if (signal.is_signalized())
		{
			result = ::testing::AssertionFailure() << "signal stayed raised in round " << round;
		}
	}

	requested = stopped;
	return result;
}

class lock_given_back_on_request
{
public:
	void lock()
	{
		if (!std::exchange(_announced, true))
			_wanted_back.set_value();

		_given_back.wait();
	}

	void unlock() noexcept
	{
	}

	[[nodiscard]] std::future<void> wanted_back()
	{
		return _wanted_back.get_future();
	}

	void give_back()
	{
		_give_back.set_value();
	}

private:
	std::promise<void> _wanted_back;
	std::promise<void> _give_back;
	std::shared_future<void> _given_back = _give_back.get_future().share();
	bool _announced = false;
};

template <class _Wait>
[[nodiscard]] ::testing::AssertionResult signalize_returns_while_predicate_of_woken_waiter_runs(_Wait&& wait_for_signal)
{
	condition_signal signal;
	std::mutex mutex;
	std::atomic<bool> waiter_blocked = false;
	std::latch predicate_started{ 1 };
	std::unique_lock lock(mutex);
	auto signalizer = std::async(std::launch::async, [&]()
		{
			{
				std::lock_guard blocked(mutex);
			}

			waiter_blocked = true;
			signal.signalize();
			predicate_started.wait();
			signal.signalize();
		});
	bool announced = false;
	bool signalize_returned = false;
	auto predicate = [&]()
	{
		if (!waiter_blocked)
			return false;

		if (!std::exchange(announced, true))
			predicate_started.count_down();

		signalize_returned = finishes_in_time(signalizer);
		return true;
	};

	wait_for_signal(signal, lock, predicate);

	if (!signalize_returned)
		return ::testing::AssertionFailure() << "signalize() waited for the predicate to return";

	return ::testing::AssertionSuccess();
}

struct lvalue_only_predicate
{
	bool operator()() &
	{
		return true;
	}
};

template <class _Signal, class _Predicate>
[[nodiscard]] bool wait_for_signal(_Signal& signal, _Predicate&& predicate)
{
	if constexpr (std::same_as<_Signal, semaphore_signal>)
	{
		return signal.wait_for(wait_timeout, predicate);
	}
	else
	{
		std::mutex mutex;
		std::unique_lock lock(mutex);
		return signal.wait_for(lock, wait_timeout, predicate);
	}
}

template <class _Signal>
struct signals_of_two_waiters
{
	explicit signals_of_two_waiters(bool leaves_through_predicate)
	{
		std::latch waiting{ 2 };
		std::latch signalized{ 1 };
		auto wait = [&]()
		{
			return wait_for_signal(signal, [&, announced = false]() mutable
				{
					if (std::exchange(announced, true))
						return false;

					waiting.count_down();
					signalized.wait();
					return leaves_through_predicate;
				});
		};
		auto first_waiter = std::async(std::launch::async, wait);
		auto second_waiter = std::async(std::launch::async, wait);
		waiting.wait();
		signal.signalize();
		signal.signalize();
		signal.signalize();
		signalized.count_down();
		first_released = first_waiter.get();
		second_released = second_waiter.get();
	}

	_Signal signal;
	bool first_released = false;
	bool second_released = false;
};

class test_signal : public ::testing::Test
{
protected:
	void wait_until_waiters_released_mutex(std::latch& holding_mutex)
	{
		holding_mutex.wait();
		std::lock_guard lock(_condition_mutex);
	}

	std::mutex _condition_mutex;
};

TEST_F(test_signal, semaphore_signal_raised_before_wait_releases_next_waiter)
{
	semaphore_signal signal;
	signal.signalize();
	const bool raised_before_wait = signal.is_signalized();

	signal.wait();

	ASSERT_TRUE(raised_before_wait);
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, condition_signal_raised_before_wait_releases_next_waiter)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();
	const bool raised_before_wait = signal.is_signalized();

	signal.wait(lock);

	ASSERT_TRUE(raised_before_wait);
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, semaphore_signal_releases_one_waiter_for_each_signalize)
{
	semaphore_signal signal;
	std::counting_semaphore<2> released(0);
	auto wait_for_signal = [&]()
	{
		signal.wait();
		released.release();
	};
	auto first_waiter = std::async(std::launch::async, wait_for_signal);
	auto second_waiter = std::async(std::launch::async, wait_for_signal);

	signal.signalize();
	const bool one_released = released.try_acquire_for(wait_timeout);
	const bool other_released_by_same_signal = released.try_acquire_for(50ms);
	signal.signalize();
	const bool other_released = released.try_acquire_for(wait_timeout);

	ASSERT_TRUE(one_released);
	ASSERT_FALSE(other_released_by_same_signal);
	ASSERT_TRUE(other_released);
}

TEST_F(test_signal, condition_signal_releases_one_waiter_for_each_signalize)
{
	condition_signal signal;
	std::counting_semaphore<2> released(0);
	auto wait_for_signal = [&]()
	{
		std::unique_lock lock(_condition_mutex);
		signal.wait(lock);
		released.release();
	};
	auto first_waiter = std::async(std::launch::async, wait_for_signal);
	auto second_waiter = std::async(std::launch::async, wait_for_signal);

	signal.signalize();
	const bool one_released = released.try_acquire_for(wait_timeout);
	const bool other_released_by_same_signal = released.try_acquire_for(50ms);
	signal.signalize();
	const bool other_released = released.try_acquire_for(wait_timeout);

	ASSERT_TRUE(one_released);
	ASSERT_FALSE(other_released_by_same_signal);
	ASSERT_TRUE(other_released);
}

TEST_F(test_signal, manual_signal_releases_every_waiter_and_stays_raised)
{
	manual_signal signal;
	std::latch holding_mutex(2);
	auto wait_for_signal = [&]()
	{
		std::unique_lock lock(_condition_mutex);
		holding_mutex.count_down();
		signal.wait(lock);
	};
	auto first_waiter = std::async(std::launch::async, wait_for_signal);
	auto second_waiter = std::async(std::launch::async, wait_for_signal);
	wait_until_waiters_released_mutex(holding_mutex);

	signal.signalize();

	ASSERT_TRUE(finishes_in_time(first_waiter));
	ASSERT_TRUE(finishes_in_time(second_waiter));
	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, raised_manual_signal_releases_every_later_waiter)
{
	manual_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();

	const bool first_released = signal.wait_for(lock, 0ms);
	const bool second_released = signal.wait_for(lock, 0ms);

	ASSERT_TRUE(first_released);
	ASSERT_TRUE(second_released);
}

TEST_F(test_signal, reset_lowers_manual_signal)
{
	manual_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();

	signal.reset();

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_FALSE(signal.wait_for(lock, 0ms));
}

TEST_F(test_signal, manual_signal_lowered_by_reset_holds_waiter_until_next_signalize)
{
	manual_signal signal;
	signal.signalize();
	signal.reset();
	std::latch holding_mutex(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	wait_until_waiters_released_mutex(holding_mutex);
	const auto status_before_signal = waiter.wait_for(50ms);

	signal.signalize();

	ASSERT_EQ(status_before_signal, std::future_status::timeout);
	ASSERT_TRUE(finishes_in_time(waiter));
}

TEST_F(test_signal, reset_alone_releases_no_waiter)
{
	manual_signal signal;
	std::latch holding_mutex(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			return signal.wait_for(lock, 200ms);
		});
	wait_until_waiters_released_mutex(holding_mutex);

	signal.reset();

	ASSERT_FALSE(waiter.get());
}

TEST_F(test_signal, reset_right_after_signalize_still_releases_waiter)
{
	manual_signal signal;
	std::latch holding_mutex(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	wait_until_waiters_released_mutex(holding_mutex);

	signal.signalize();
	signal.reset();
	const bool released = finishes_in_time(waiter);
	if (!released)
		signal.signalize();

	ASSERT_TRUE(released);
}

TEST_F(test_signal, signal_version_counts_every_signalize)
{
	condition_signal signal;

	signal.signalize();
	signal.signalize_all();

	ASSERT_EQ(signal.get_signal_version(), 2u);
}

TEST_F(test_signal, semaphore_signal_version_counts_every_signalize)
{
	semaphore_signal signal;

	signal.signalize();
	signal.signalize();

	ASSERT_EQ(signal.get_signal_version(), 2u);
}

TEST_F(test_signal, reset_version_counts_every_reset)
{
	manual_signal signal;

	signal.reset();
	signal.reset();

	ASSERT_EQ(signal.get_reset_version(), 2u);
}

TEST_F(test_signal, signalize_all_releases_every_waiter_and_keeps_no_signal)
{
	condition_signal signal;
	std::latch holding_mutex(2);
	auto wait_for_signal = [&]()
	{
		std::unique_lock lock(_condition_mutex);
		holding_mutex.count_down();
		signal.wait(lock);
	};
	auto first_waiter = std::async(std::launch::async, wait_for_signal);
	auto second_waiter = std::async(std::launch::async, wait_for_signal);
	wait_until_waiters_released_mutex(holding_mutex);

	signal.signalize_all();
	const bool raised_for_next_waiter = signal.is_signalized();

	ASSERT_TRUE(finishes_in_time(first_waiter));
	ASSERT_TRUE(finishes_in_time(second_waiter));
	ASSERT_FALSE(raised_for_next_waiter);
}

TEST_F(test_signal, signalize_all_without_waiter_is_kept_for_next_waiter)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);

	signal.signalize_all();

	ASSERT_TRUE(signal.wait_for(lock, 0ms));
}

TEST_F(test_signal, signalize_all_without_waiter_releases_only_next_waiter)
{
	condition_signal signal;
	signal.signalize_all();
	{
		std::unique_lock lock(_condition_mutex);
		ASSERT_TRUE(signal.wait_for(lock, 0ms));
	}

	std::latch holding_mutex(1);
	auto later_waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	wait_until_waiters_released_mutex(holding_mutex);
	const auto status_before_signal = later_waiter.wait_for(50ms);

	signal.signalize();

	ASSERT_EQ(status_before_signal, std::future_status::timeout);
	ASSERT_TRUE(finishes_in_time(later_waiter));
}

TEST_F(test_signal, signalize_all_after_waiter_left_is_kept_for_next_waiter)
{
	condition_signal signal;
	std::latch holding_mutex(1);
	auto earlier_waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	wait_until_waiters_released_mutex(holding_mutex);
	signal.signalize();
	ASSERT_TRUE(finishes_in_time(earlier_waiter));

	signal.signalize_all();

	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, signalize_all_after_timed_waiter_left_is_kept_for_next_waiter)
{
	condition_signal signal;
	std::latch holding_mutex(1);
	auto earlier_waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			return signal.wait_for(lock, 60s);
		});
	wait_until_waiters_released_mutex(holding_mutex);
	signal.signalize();
	ASSERT_TRUE(finishes_in_time(earlier_waiter));

	signal.signalize_all();

	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, signalize_all_raises_manual_signal)
{
	manual_signal signal;

	signal.signalize_all();

	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, semaphore_wait_with_true_predicate_leaves_signal_raised)
{
	semaphore_signal signal;
	signal.signalize();

	signal.wait([]()
		{
			return true;
		});

	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, condition_wait_with_true_predicate_leaves_signal_raised)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();

	signal.wait(lock, []()
		{
			return true;
		});

	ASSERT_TRUE(signal.is_signalized());
}

TEST_F(test_signal, semaphore_wait_for_without_signal_times_out)
{
	semaphore_signal signal;

	ASSERT_FALSE(signal.wait_for(0ms));
}

TEST_F(test_signal, condition_wait_for_without_signal_times_out)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);

	ASSERT_FALSE(signal.wait_for(lock, 0ms));
}

TEST_F(test_signal, semaphore_wait_for_takes_raised_signal)
{
	semaphore_signal signal;
	signal.signalize();

	const bool released = signal.wait_for(0ms);

	ASSERT_TRUE(released);
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, condition_wait_for_takes_raised_signal)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();

	const bool released = signal.wait_for(lock, 0ms);

	ASSERT_TRUE(released);
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, semaphore_wait_for_checks_predicate_again_when_time_runs_out)
{
	semaphore_signal signal;
	int calls = 0;

	ASSERT_TRUE(signal.wait_for(0ms, [&calls]()
		{
			return ++calls > 1;
		}));
}

TEST_F(test_signal, semaphore_wait_for_reports_signal_raised_as_time_runs_out)
{
	semaphore_signal signal;
	int calls = 0;

	ASSERT_TRUE(signal.wait_for(0ms, [&signal, &calls]()
		{
			if (++calls == 2)
				signal.signalize();

			return false;
		}));
}

TEST_F(test_signal, condition_wait_for_checks_predicate_again_when_time_runs_out)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	int calls = 0;

	ASSERT_TRUE(signal.wait_for(lock, 0ms, [&calls]()
		{
			return ++calls > 1;
		}));
}

TEST_F(test_signal, semaphore_wait_for_with_true_predicate_reports_release_without_signal)
{
	semaphore_signal signal;

	ASSERT_TRUE(signal.wait_for(0ms, []()
		{
			return true;
		}));
}

TEST_F(test_signal, condition_wait_for_with_true_predicate_reports_release_without_signal)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);

	ASSERT_TRUE(signal.wait_for(lock, 0ms, []()
		{
			return true;
		}));
}

TEST_F(test_signal, semaphore_wait_for_is_released_by_signal_raised_during_wait)
{
	ASSERT_TRUE(semaphore_wait_is_released_by_later_signal(60s));
}

TEST_F(test_signal, condition_wait_for_is_released_by_signal_raised_during_wait)
{
	ASSERT_TRUE(condition_wait_is_released_by_later_signal(60s));
}

TEST_F(test_signal, semaphore_wait_for_longest_duration_waits_for_signal)
{
	ASSERT_TRUE(semaphore_wait_is_released_by_later_signal(std::chrono::seconds::max()));
}

TEST_F(test_signal, condition_wait_for_longest_duration_waits_for_signal)
{
	ASSERT_TRUE(condition_wait_is_released_by_later_signal(std::chrono::milliseconds::max()));
}

TEST_F(test_signal, semaphore_wait_until_deadline_of_system_clock_takes_raised_signal)
{
	semaphore_signal signal;
	signal.signalize();

	ASSERT_TRUE(signal.wait_until(std::chrono::system_clock::now() + wait_timeout));
}

TEST_F(test_signal, condition_wait_until_deadline_of_system_clock_takes_raised_signal)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	signal.signalize();

	ASSERT_TRUE(signal.wait_until(lock, std::chrono::system_clock::now() + wait_timeout));
}

TEST_F(test_signal, semaphore_wait_until_passed_deadline_times_out)
{
	semaphore_signal signal;

	ASSERT_FALSE(signal.wait_until(std::chrono::steady_clock::now() - 1s));
}

TEST_F(test_signal, condition_wait_until_passed_deadline_times_out)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);

	ASSERT_FALSE(signal.wait_until(lock, std::chrono::steady_clock::now() - 1s));
}

TEST_F(test_signal, condition_wait_releases_lock_while_waiting)
{
	condition_signal signal;
	std::timed_mutex mutex;
	std::latch holding_mutex(1);
	bool locked_during_wait = false;
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	holding_mutex.wait();

	{
		const std::unique_lock lock(mutex, wait_timeout);
		locked_during_wait = lock.owns_lock();
	}
	signal.signalize();

	ASSERT_TRUE(locked_during_wait);
}

TEST_F(test_signal, condition_wait_for_releases_lock_while_waiting)
{
	condition_signal signal;
	std::timed_mutex mutex;
	std::latch holding_mutex(1);
	bool locked_during_wait = false;
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(mutex);
			holding_mutex.count_down();
			return signal.wait_for(lock, 60s);
		});
	holding_mutex.wait();

	{
		const std::unique_lock lock(mutex, wait_timeout);
		locked_during_wait = lock.owns_lock();
	}
	signal.signalize();

	ASSERT_TRUE(locked_during_wait);
}

TEST_F(test_signal, condition_wait_returns_with_lock_held)
{
	condition_signal signal;
	std::latch holding_mutex(1);
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
			return lock.owns_lock();
		});
	wait_until_waiters_released_mutex(holding_mutex);

	signal.signalize();

	ASSERT_TRUE(waiter.get());
}

TEST_F(test_signal, condition_wait_for_returns_with_lock_held_after_timeout)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);

	const bool released = signal.wait_for(lock, 0ms);

	ASSERT_FALSE(released);
	ASSERT_TRUE(lock.owns_lock());
}

TEST_F(test_signal, signalize_racing_with_start_of_wait_is_not_lost)
{
	condition_signal signal;

	ASSERT_TRUE(signalize_racing_with_start_of_wait_releases_waiter(signal, _condition_mutex));
}

TEST_F(test_signal, signalize_racing_with_start_of_wait_is_not_lost_with_plain_condition_variable)
{
	synchronization::signal<std::condition_variable> signal;

	ASSERT_TRUE(signalize_racing_with_start_of_wait_releases_waiter(signal, _condition_mutex));
}

TEST_F(test_signal, signalize_all_racing_with_start_of_wait_keeps_no_signal)
{
	ASSERT_TRUE(signalize_all_racing_with_start_of_wait_releases_only_that_wait([](condition_signal& signal, std::unique_lock<std::mutex>& lock)
		{
			signal.wait(lock);
		}));
}

TEST_F(test_signal, signalize_all_racing_with_start_of_timed_wait_keeps_no_signal)
{
	ASSERT_TRUE(signalize_all_racing_with_start_of_wait_releases_only_that_wait([](condition_signal& signal, std::unique_lock<std::mutex>& lock)
		{
			std::ignore = signal.wait_for(lock, 1h);
		}));
}

TEST_F(test_signal, signalize_all_for_waiter_taking_its_lock_back_keeps_no_signal)
{
	condition_signal signal;
	lock_given_back_on_request lock;
	auto wanted_back = lock.wanted_back();
	auto waiter = std::async(std::launch::async, [&]()
		{
			return signal.wait_for(lock, 0ms);
		});
	const bool waiter_wants_lock_back = finishes_in_time(wanted_back);

	signal.signalize_all();
	lock.give_back();

	ASSERT_TRUE(waiter_wants_lock_back);
	ASSERT_TRUE(finishes_in_time(waiter));
	ASSERT_TRUE(waiter.get());
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, second_signalize_of_raised_semaphore_signal_adds_no_release)
{
	semaphore_signal signal;
	signal.signalize();
	signal.signalize();

	signal.wait();

	ASSERT_FALSE(signal.wait_for(10ms));
}

TEST_F(test_signal, condition_wait_leaves_lvalue_predicate_intact)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	auto expected = "predicate state that does not fit into small string buffer"s;
	auto predicate = [expected]()
	{
		return !expected.empty();
	};

	signal.wait(lock, predicate);

	ASSERT_TRUE(predicate());
}

TEST_F(test_signal, semaphore_timed_wait_calls_move_only_lvalue_predicate)
{
	const semaphore_signal signal;
	auto predicate = [state = std::make_unique<bool>(true)]()
	{
		return *state;
	};

	ASSERT_TRUE(signal.wait_for(0ms, predicate));
}

TEST_F(test_signal, signalize_returns_while_predicate_of_starting_condition_wait_runs)
{
	condition_signal signal;
	std::unique_lock lock(_condition_mutex);
	std::promise<void> predicate_started;
	auto started = predicate_started.get_future();
	auto signalizer = std::async(std::launch::async, [&]()
		{
			started.wait();
			signal.signalize();
		});
	bool signalize_returned = false;

	signal.wait(lock, [&]()
		{
			predicate_started.set_value();
			signalize_returned = finishes_in_time(signalizer);
			return true;
		});

	ASSERT_TRUE(signalize_returned);
}

TEST_F(test_signal, signalize_returns_while_predicate_of_woken_condition_wait_runs)
{
	ASSERT_TRUE(signalize_returns_while_predicate_of_woken_waiter_runs([](condition_signal& signal, std::unique_lock<std::mutex>& lock, auto& predicate)
		{
			signal.wait(lock, predicate);
		}));
}

TEST_F(test_signal, signalize_returns_while_predicate_of_woken_timed_condition_wait_runs)
{
	ASSERT_TRUE(signalize_returns_while_predicate_of_woken_waiter_runs([](condition_signal& signal, std::unique_lock<std::mutex>& lock, auto& predicate)
		{
			std::ignore = signal.wait_for(lock, 1h, predicate);
		}));
}

TEST_F(test_signal, condition_waiter_leaving_through_predicate_passes_signal_on)
{
	condition_signal signal;
	bool stopped = false;
	std::latch holding_mutex{ 2 };
	auto wait_until_stopped = [&]()
	{
		std::unique_lock lock(_condition_mutex);
		holding_mutex.count_down();
		signal.wait(lock, [&]()
			{
				return stopped;
			});
	};
	auto first = std::async(std::launch::async, wait_until_stopped);
	auto second = std::async(std::launch::async, wait_until_stopped);
	const auto release_waiters = utility::make_finally([&]()
		{
			signal.signalize_all();
		});
	wait_until_waiters_released_mutex(holding_mutex);
	{
		std::lock_guard lock(_condition_mutex);
		stopped = true;
	}

	signal.signalize();

	ASSERT_TRUE(finishes_in_time(first));
	ASSERT_TRUE(finishes_in_time(second));
}

TEST_F(test_signal, semaphore_waiter_leaving_through_predicate_passes_signal_on)
{
	semaphore_signal signal;
	std::atomic<bool> stopped = false;
	std::latch waiting{ 2 };
	auto wait_until_stopped = [&]()
	{
		bool announced = false;
		signal.wait([&]()
			{
				if (!std::exchange(announced, true))
					waiting.count_down();

				return stopped.load();
			});
	};
	auto first = std::async(std::launch::async, wait_until_stopped);
	auto second = std::async(std::launch::async, wait_until_stopped);
	const auto release_waiters = utility::make_finally([&]()
		{
			signal.signalize();
		});
	waiting.wait();
	stopped = true;

	signal.signalize();

	ASSERT_TRUE(finishes_in_time(first));
	ASSERT_TRUE(finishes_in_time(second));
}

TEST_F(test_signal, signalize_all_after_signalize_keeps_no_signal)
{
	condition_signal signal;
	std::latch holding_mutex{ 1 };
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			holding_mutex.count_down();
			signal.wait(lock);
		});
	holding_mutex.wait();
	{
		std::lock_guard lock(_condition_mutex);
		signal.signalize();
		signal.signalize_all();
	}

	ASSERT_TRUE(finishes_in_time(waiter));
	ASSERT_FALSE(signal.is_signalized());
}

TEST_F(test_signal, semaphore_signal_may_be_destroyed_as_soon_as_wait_returns)
{
	for (int round = 0; round < 20000; round++)
	{
		auto signal = std::make_unique<semaphore_signal>();
		auto signaler = std::async(std::launch::async, [signaled = signal.get()]()
			{
				signaled->signalize();
			});

		signal->wait();
		signal.reset();
		signaler.get();
	}
}

TEST_F(test_signal, condition_signal_may_be_destroyed_as_soon_as_wait_returns)
{
	for (int round = 0; round < 20000; round++)
	{
		auto signal = std::make_unique<synchronization::signal<std::condition_variable>>();
		auto signaler = std::async(std::launch::async, [signaled = signal.get()]()
			{
				signaled->signalize();
			});

		std::unique_lock lock(_condition_mutex);
		signal->wait(lock);
		signal.reset();
		lock.unlock();
		signaler.get();
	}
}

TEST_F(test_signal, manual_reset_needs_condition_variable)
{
	static_assert(signal_exists<std::condition_variable, true>);
	static_assert(signal_exists<std::binary_semaphore, false>);
	static_assert(!signal_exists<std::binary_semaphore, true>);
}

TEST_F(test_signal, semaphore_signal_needs_binary_semaphore)
{
	static_assert(!signal_exists<std::counting_semaphore<5>, false>);
}

TEST_F(test_signal, reset_needs_manual_reset_signal)
{
	static_assert(resettable<manual_signal>);
	static_assert(!resettable<condition_signal>);
	static_assert(!resettable<semaphore_signal>);
}

TEST_F(test_signal, signalize_all_needs_condition_variable)
{
	static_assert(releases_all_waiters<condition_signal>);
	static_assert(releases_all_waiters<manual_signal>);
	static_assert(!releases_all_waiters<semaphore_signal>);
}

TEST_F(test_signal, signalize_and_reset_may_throw)
{
	static_assert(!noexcept(std::declval<semaphore_signal&>().signalize()));
	static_assert(!noexcept(std::declval<condition_signal&>().signalize()));
	static_assert(!noexcept(std::declval<condition_signal&>().signalize_all()));
	static_assert(!noexcept(std::declval<manual_signal&>().reset()));
}

TEST_F(test_signal, predicate_needs_only_call_through_lvalue)
{
	semaphore_signal signal;

	ASSERT_TRUE(signal.wait_for(10s, lvalue_only_predicate{}));
}

TEST_F(test_signal, semaphore_signals_close_together_release_as_many_waiters)
{
	const signals_of_two_waiters<semaphore_signal> waiters(false);

	ASSERT_TRUE(waiters.first_released);
	ASSERT_TRUE(waiters.second_released);
	ASSERT_FALSE(waiters.signal.is_signalized());
}

TEST_F(test_signal, semaphore_waiters_leaving_through_predicate_leave_one_signal)
{
	signals_of_two_waiters<semaphore_signal> waiters(true);
	const auto never = []()
	{
		return false;
	};

	ASSERT_TRUE(waiters.signal.is_signalized());
	ASSERT_TRUE(wait_for_signal(waiters.signal, never));
	ASSERT_FALSE(waiters.signal.is_signalized());
}

TEST_F(test_signal, condition_signals_close_together_release_as_many_waiters)
{
	const signals_of_two_waiters<condition_signal> waiters(false);

	ASSERT_TRUE(waiters.first_released);
	ASSERT_TRUE(waiters.second_released);
	ASSERT_FALSE(waiters.signal.is_signalized());
}

TEST_F(test_signal, condition_waiters_leaving_through_predicate_leave_one_signal)
{
	signals_of_two_waiters<condition_signal> waiters(true);
	const auto never = []()
	{
		return false;
	};

	ASSERT_TRUE(waiters.signal.is_signalized());
	ASSERT_TRUE(wait_for_signal(waiters.signal, never));
	ASSERT_FALSE(waiters.signal.is_signalized());
}

TEST_F(test_signal, signalize_all_releases_waiter_in_its_first_predicate)
{
	condition_signal signal;
	std::latch first_waiting{ 1 };
	std::latch second_waiting{ 1 };
	std::latch signalized{ 1 };
	auto first_waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock lock(_condition_mutex);
			first_waiting.count_down();
			signal.wait(lock);
		});
	wait_until_waiters_released_mutex(first_waiting);
	auto second_waiter = std::async(std::launch::async, [&]()
		{
			return wait_for_signal(signal, [&, announced = false]() mutable
				{
					if (!std::exchange(announced, true))
					{
						second_waiting.count_down();
						signalized.wait();
					}
					return false;
				});
		});
	second_waiting.wait();

	signal.signalize_all();
	signalized.count_down();

	ASSERT_TRUE(finishes_in_time(first_waiter));
	ASSERT_TRUE(second_waiter.get());
}

} // namespace
} // namespace framework_tests
