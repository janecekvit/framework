#include "janecekvit/synchronization/signal.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <gtest/gtest.h>
#include <latch>
#include <list>
#include <memory>
#include <mutex>
#include <semaphore>
#include <string>
#include <thread>
#include <utility>

using namespace janecekvit;
using namespace std::string_literals;
using namespace std::chrono_literals;

namespace framework_tests
{

namespace
{
std::future<void> add_task(std::function<void()>&& task)
{
	auto future = std::async(std::launch::async, [task = std::move(task)]()
		{
			task();
		});

	std::this_thread::yield();
	return future;
}

template <typename _SyncPrimitive, bool _ManualReset>
void wait_for_change(synchronization::signal<_SyncPrimitive, _ManualReset>& signal)
{
	const auto old_signal_version = signal.get_signal_version();
	while (signal.is_signalized() && old_signal_version == signal.get_signal_version())
		std::this_thread::yield();
}

void wait_for_tasks(std::list<std::reference_wrapper<std::future<void>>> tasks)
{
	for (auto&& task : tasks)
		task.get().get();
}

class test_signal : public ::testing::Test
{
protected:
	std::mutex _condition_mutex;
};

TEST_F(test_signal, persistent_state_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::atomic<int> woke_up_counter = 0;

	signal.signalize();

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	auto task1 = add_task([&]()
		{
			std::unique_lock<std::mutex> lock(_condition_mutex);
			signal.wait(lock);
			woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
		});

	task1.get();

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_EQ(1, woke_up_counter.load());
}

TEST_F(test_signal, persistent_state_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;
	std::atomic<int> woke_up_counter = 0;

	signal.signalize();

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	auto task1 = add_task([&]()
		{
			signal.wait();
			woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
		});

	task1.get();

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_EQ(1, woke_up_counter.load());
}

TEST_F(test_signal, auto_reset_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::atomic<int> woke_up_counter = 0;
	auto callback = [&]()
	{
		std::unique_lock<std::mutex> lock(_condition_mutex);
		signal.wait(lock);
		woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
	};

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_signal_version());

	auto task1 = add_task(callback);
	auto task2 = add_task(callback);

	signal.signalize();
	wait_for_change(signal);

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());

	signal.signalize();
	wait_for_change(signal);

	ASSERT_EQ(2, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());

	wait_for_tasks({ task1, task2 });
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, auto_reset_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;
	std::atomic<int> woke_up_counter = 0;
	auto callback = [&]()
	{
		signal.wait();
		woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
	};

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_signal_version());

	auto task1 = add_task(callback);
	auto task2 = add_task(callback);

	signal.signalize();
	wait_for_change(signal);

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());

	signal.signalize();
	wait_for_change(signal);

	ASSERT_EQ(2, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());

	wait_for_tasks({ task1, task2 });
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, manual_reset_condition_variable)
{
	synchronization::signal<std::condition_variable_any, true> signal;
	std::atomic<int> woke_up_counter = 0;
	std::latch waiters_ready(2);
	auto callback = [&]()
	{
		std::unique_lock<std::mutex> lock(_condition_mutex);
		waiters_ready.count_down();
		signal.wait(lock);
		woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
	};

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_signal_version());

	auto task1 = add_task(callback);
	auto task2 = add_task(callback);

	waiters_ready.wait();
	{
		// Both waiters released the mutex inside wait, so both are blocked before signalize.
		std::lock_guard<std::mutex> lock(_condition_mutex);
	}

	signal.signalize();
	wait_for_tasks({ task1, task2 });

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, manual_reset_with_reset_condition_variable)
{
	synchronization::signal<std::condition_variable_any, true> signal;
	std::atomic<int> woke_up_counter = 0;
	auto callback = [&]()
	{
		std::unique_lock<std::mutex> lock(_condition_mutex);
		signal.wait(lock);
		woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
	};

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_signal_version());
	ASSERT_EQ(0, signal.get_reset_version());

	auto task1 = add_task(callback);

	signal.signalize();
	wait_for_tasks({ task1 });

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_reset_version());
	ASSERT_EQ(1, woke_up_counter.load());

	signal.reset();

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_reset_version());

	auto task2 = add_task(callback);
	auto task3 = add_task(callback);

	signal.signalize();
	wait_for_tasks({ task2, task3 });

	ASSERT_EQ(2, signal.get_signal_version());
	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_reset_version());
	ASSERT_EQ(3, woke_up_counter.load());
}

TEST_F(test_signal, signalize_all_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::atomic<int> woke_up_counter = 0;
	std::atomic<int> future_ready_counter = 0;
	auto callback = [&]()
	{
		std::unique_lock<std::mutex> lock(_condition_mutex);
		future_ready_counter.fetch_add(1, std::memory_order_acq_rel);
		signal.wait(lock);
		woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
	};

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(0, signal.get_signal_version());

	auto task1 = add_task(callback);
	auto task2 = add_task(callback);

	while (future_ready_counter.load(std::memory_order_acquire) != 2)
		std::this_thread::yield();

	{
		// Both waiters released the mutex inside wait, so both are blocked before signalize_all.
		std::lock_guard<std::mutex> lock(_condition_mutex);
	}

	signal.signalize_all();

	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_FALSE(signal.is_signalized());

	wait_for_tasks({ task1, task2 });
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, wait_predicate_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::atomic<int> woke_up_counter = 0;

	signal.signalize();

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	{
		std::unique_lock<std::mutex> lock(_condition_mutex);
		signal.wait(lock, [&]()
			{
				woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
				return true;
			});
	}

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	auto task1 = add_task([&]()
		{
			std::unique_lock<std::mutex> lock(_condition_mutex);
			signal.wait(lock, [&]()
				{
					woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
					return false;
				});
		});

	task1.get();

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, wait_predicate_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;
	std::atomic<int> woke_up_counter = 0;

	signal.signalize();

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	signal.wait([&]()
		{
			woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
			return true;
		});

	ASSERT_TRUE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());

	auto task1 = add_task([&]()
		{
			signal.wait([&]()
				{
					woke_up_counter.fetch_add(1, std::memory_order_acq_rel);
					return false;
				});
		});

	task1.get();

	ASSERT_FALSE(signal.is_signalized());
	ASSERT_EQ(1, signal.get_signal_version());
	ASSERT_EQ(2, woke_up_counter.load());
}

TEST_F(test_signal, wait_for_predicate_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::unique_lock<std::mutex> lock(_condition_mutex);

	ASSERT_TRUE(signal.wait_for(lock, 0ms, []()
		{
			return true;
		}));

	ASSERT_FALSE(signal.wait_for(lock, 0ms));

	signal.signalize();
	ASSERT_TRUE(signal.wait_for(lock, 0ms));
}

TEST_F(test_signal, wait_for_predicate_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;

	ASSERT_TRUE(signal.wait_for(0ms, []()
		{
			return true;
		}));

	ASSERT_FALSE(signal.wait_for(0ms));

	signal.signalize();
	ASSERT_TRUE(signal.wait_for(0ms));
}

TEST_F(test_signal, wait_until_predicate_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::unique_lock<std::mutex> lock(_condition_mutex);

	ASSERT_TRUE(signal.wait_until(lock, std::chrono::steady_clock::now(), []()
		{
			return true;
		}));

	ASSERT_FALSE(signal.wait_until(lock, std::chrono::steady_clock::now()));

	signal.signalize();
	ASSERT_TRUE(signal.wait_until(lock, std::chrono::steady_clock::now()));
}

TEST_F(test_signal, wait_until_predicate_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;

	ASSERT_TRUE(signal.wait_until(std::chrono::steady_clock::now(), []()
		{
			return true;
		}));

	ASSERT_FALSE(signal.wait_until(std::chrono::steady_clock::now()));

	signal.signalize();
	ASSERT_TRUE(signal.wait_until(std::chrono::steady_clock::now()));
}

TEST_F(test_signal, no_lost_wakeup_condition_variable)
{
	auto run_rounds = [](auto& signal, std::mutex& mutex)
	{
		for (int round = 0; round < 20000; round++)
		{
			auto waiter = std::async(std::launch::async, [&]()
				{
					std::unique_lock<std::mutex> lock(mutex);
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
	};

	synchronization::signal<std::condition_variable_any> any_signal;
	ASSERT_TRUE(run_rounds(any_signal, _condition_mutex));

	synchronization::signal<std::condition_variable> plain_signal;
	ASSERT_TRUE(run_rounds(plain_signal, _condition_mutex));
}

TEST_F(test_signal, signalize_twice_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;
	signal.signalize();
	signal.signalize();

	signal.wait();
	ASSERT_FALSE(signal.wait_for(10ms));
}

TEST_F(test_signal, manual_reset_does_not_release_waiter_condition_variable)
{
	synchronization::signal<std::condition_variable_any, true> signal;
	std::atomic<bool> waiting = false;
	auto task = std::async(std::launch::async, [&]()
		{
			std::unique_lock<std::mutex> lock(_condition_mutex);
			waiting = true;
			return signal.wait_for(lock, 200ms);
		});

	while (!waiting)
		std::this_thread::yield();

	{
		std::lock_guard<std::mutex> lock(_condition_mutex);
	}

	signal.reset();
	ASSERT_FALSE(task.get());
}

TEST_F(test_signal, manual_reset_signalize_then_reset_releases_waiter_condition_variable)
{
	synchronization::signal<std::condition_variable_any, true> signal;
	std::atomic<bool> waiting = false;
	auto task = std::async(std::launch::async, [&]()
		{
			std::unique_lock<std::mutex> lock(_condition_mutex);
			waiting = true;
			signal.wait(lock);
		});

	while (!waiting)
		std::this_thread::yield();

	{
		std::lock_guard<std::mutex> lock(_condition_mutex);
	}

	signal.signalize();
	signal.reset();

	const auto status = task.wait_for(5s);
	if (status != std::future_status::ready)
		signal.signalize();

	ASSERT_EQ(std::future_status::ready, status);
}

TEST_F(test_signal, wait_for_longest_duration_waits_for_signal_semaphore)
{
	synchronization::signal<std::binary_semaphore> signal;
	std::latch waiting{ 1 };
	auto waiter = std::async(std::launch::async, [&]()
		{
			bool announced = false;
			return signal.wait_for(std::chrono::seconds::max(), [&]()
				{
					if (!std::exchange(announced, true))
						waiting.count_down();

					return false;
				});
		});

	waiting.wait();
	signal.signalize();

	ASSERT_EQ(waiter.wait_for(10s), std::future_status::ready);
	ASSERT_TRUE(waiter.get());
}

TEST_F(test_signal, wait_for_longest_duration_waits_for_signal_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::latch waiting{ 1 };
	auto waiter = std::async(std::launch::async, [&]()
		{
			std::unique_lock<std::mutex> lock(_condition_mutex);
			bool announced = false;
			return signal.wait_for(lock, std::chrono::milliseconds::max(), [&]()
				{
					if (!std::exchange(announced, true))
						waiting.count_down();

					return false;
				});
		});

	waiting.wait();
	signal.signalize();

	ASSERT_EQ(waiter.wait_for(10s), std::future_status::ready);
	ASSERT_TRUE(waiter.get());
}

TEST_F(test_signal, lvalue_predicate_is_not_moved_condition_variable)
{
	synchronization::signal<std::condition_variable_any> signal;
	std::unique_lock<std::mutex> lock(_condition_mutex);
	auto expected = "predicate state that does not fit into small string buffer"s;
	auto predicate = [expected]()
	{
		return !expected.empty();
	};

	signal.wait(lock, predicate);
	ASSERT_TRUE(predicate());
}

TEST_F(test_signal, waiter_destroys_signal_right_after_wait_semaphore)
{
	for (int round = 0; round < 20000; round++)
	{
		auto signal = std::make_unique<synchronization::signal<>>();
		auto signaler = std::async(std::launch::async, [signaled = signal.get()]()
			{
				signaled->signalize();
			});

		signal->wait();
		signal.reset();
		signaler.get();
	}
}

TEST_F(test_signal, waiter_destroys_signal_right_after_wait_condition_variable)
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

TEST_F(test_signal, signalize_may_throw)
{
	const bool semaphore_is_noexcept = noexcept(std::declval<synchronization::signal<>&>().signalize());
	const bool condition_variable_is_noexcept = noexcept(std::declval<synchronization::signal<std::condition_variable>&>().signalize_all());
	const bool reset_is_noexcept = noexcept(std::declval<synchronization::signal<std::condition_variable, true>&>().reset());

	ASSERT_FALSE(semaphore_is_noexcept);
	ASSERT_FALSE(condition_variable_is_noexcept);
	ASSERT_FALSE(reset_is_noexcept);
}

} // namespace
} // namespace framework_tests
