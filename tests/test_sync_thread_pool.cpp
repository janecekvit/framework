#include "janecekvit/thread/sync_thread_pool.h"

#include <atomic>
#include <chrono>
#include <future>
#include <gtest/gtest.h>
#include <list>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

using namespace janecekvit::thread;
using namespace std::chrono_literals;

#if defined(JANECEKVIT_HAS_JTHREAD)

namespace framework_tests
{
namespace
{
constexpr size_t worker_count = 4;
constexpr auto wait_timeout = 10s;

template <class _Result>
[[nodiscard]] bool finishes_in_time(const std::future<_Result>& task)
{
	return task.wait_for(wait_timeout) == std::future_status::ready;
}

struct throwing_copy_task
{
	throwing_copy_task() = default;

	throwing_copy_task(const throwing_copy_task&)
	{
		throw std::runtime_error("copy");
	}

	void operator()() const
	{
	}
};

class copy_counting_task
{
public:
	explicit copy_counting_task(int& copies) noexcept
		: _copies(&copies)
	{
	}

	copy_counting_task(const copy_counting_task& other) noexcept
		: _copies(other._copies)
	{
		++*_copies;
	}

	copy_counting_task(copy_counting_task&&) noexcept = default;
	copy_counting_task& operator=(const copy_counting_task&) = delete;
	copy_counting_task& operator=(copy_counting_task&&) = delete;
	~copy_counting_task() = default;

	void operator()() const noexcept
	{
	}

private:
	int* _copies = nullptr;
};

struct exposed_pool : sync_thread_pool
{
	using sync_thread_pool::_add_workers;
	using sync_thread_pool::sync_thread_pool;
};

class [[nodiscard]] busy_worker
{
public:
	explicit busy_worker(sync_thread_pool& pool)
	{
		auto started = _started.get_future();
		_finished = pool.add_waitable_task([this, released = _release.get_future().share()]()
			{
				_started.set_value();
				released.wait();
			});
		_running = started.wait_for(wait_timeout) == std::future_status::ready;
	}

	busy_worker(const busy_worker&) = delete;
	busy_worker(busy_worker&&) = delete;
	busy_worker& operator=(const busy_worker&) = delete;
	busy_worker& operator=(busy_worker&&) = delete;

	~busy_worker()
	{
		release();
	}

	[[nodiscard]] bool is_running() const noexcept
	{
		return _running;
	}

	void release()
	{
		if (!std::exchange(_released, true))
			_release.set_value();
	}

private:
	std::promise<void> _started;
	std::promise<void> _release;
	std::future<void> _finished;
	bool _running = false;
	bool _released = false;
};

struct rvalue_only_task
{
	void operator()() &&
	{
	}
};

struct lvalue_only_task
{
	void operator()() &
	{
	}
};

template <class _Task>
concept accepts_task = requires(sync_thread_pool& pool, _Task&& task) {
	pool.add_task(std::forward<_Task>(task));
	pool.add_waitable_task(std::forward<_Task>(task));
};

struct task_using_pool
{
	task_using_pool(sync_thread_pool& used_pool, int& made_copies)
		: pool(used_pool)
		, copies(made_copies)
	{
	}

	task_using_pool(const task_using_pool& other)
		: pool(other.pool)
		, copies(other.copies)
	{
		if (++copies == 2)
			throw std::runtime_error("copy");
	}

	task_using_pool& operator=(const task_using_pool&) = delete;

	~task_using_pool()
	{
		std::ignore = pool.size();
	}

	void operator()() const
	{
	}

	sync_thread_pool& pool;
	int& copies;
};

class test_sync_thread_pool : public ::testing::Test
{
};

TEST_F(test_sync_thread_pool, pool_size_is_number_of_workers)
{
	sync_thread_pool pool(worker_count);

	ASSERT_EQ(pool.pool_size(), worker_count);
}

TEST_F(test_sync_thread_pool, pool_without_workers_is_rejected)
{
	ASSERT_THROW(sync_thread_pool pool(0), std::invalid_argument);
}

TEST_F(test_sync_thread_pool, size_does_not_convert_to_pool)
{
	static_assert(std::is_constructible_v<sync_thread_pool, size_t>);
	static_assert(!std::is_convertible_v<size_t, sync_thread_pool>);
}

TEST_F(test_sync_thread_pool, callable_added_to_idle_pool_runs_before_pool_is_destroyed)
{
	std::promise<void> executed;
	sync_thread_pool pool(1);
	auto earlier_task = pool.add_waitable_task([]()
		{
		});
	ASSERT_TRUE(finishes_in_time(earlier_task));

	pool.add_task([&executed]()
		{
			executed.set_value();
		});

	ASSERT_TRUE(finishes_in_time(executed.get_future()));
}

TEST_F(test_sync_thread_pool, packaged_task_added_to_idle_pool_runs_before_pool_is_destroyed)
{
	std::packaged_task<void()> task([]()
		{
		});
	auto executed = task.get_future();
	sync_thread_pool pool(1);
	auto earlier_task = pool.add_waitable_task([]()
		{
		});
	ASSERT_TRUE(finishes_in_time(earlier_task));

	pool.add_task(std::move(task));

	ASSERT_TRUE(finishes_in_time(executed));
}

TEST_F(test_sync_thread_pool, waitable_task_gives_result_of_callable)
{
	sync_thread_pool pool(worker_count);

	auto result = pool.add_waitable_task([]()
		{
			return 5;
		});

	ASSERT_TRUE(finishes_in_time(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, waitable_packaged_task_gives_its_result)
{
	sync_thread_pool pool(worker_count);

	auto result = pool.add_waitable_task(std::packaged_task<int()>([]()
		{
			return 5;
		}));

	ASSERT_TRUE(finishes_in_time(result));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, exception_from_waitable_task_is_stored_in_its_future)
{
	sync_thread_pool pool(worker_count);

	auto result = pool.add_waitable_task([]()
		{
			throw std::runtime_error("task failure");
		});

	ASSERT_TRUE(finishes_in_time(result));
	ASSERT_THROW(result.get(), std::runtime_error);
}

TEST_F(test_sync_thread_pool, exception_from_task_is_discarded_and_worker_runs_next_task)
{
	sync_thread_pool pool(1);
	pool.add_task([]()
		{
			throw std::runtime_error("task failure");
		});

	auto next = pool.add_waitable_task([]()
		{
			return 5;
		});

	ASSERT_TRUE(finishes_in_time(next));
	ASSERT_EQ(next.get(), 5);
}

TEST_F(test_sync_thread_pool, every_added_task_runs_once)
{
	constexpr int task_count = 1000;
	std::atomic<int> executed = 0;
	sync_thread_pool pool(worker_count);
	std::list<std::future<void>> results;

	for (int task_index = 0; task_index < task_count; task_index++)
	{
		results.emplace_back(pool.add_waitable_task([&executed]()
			{
				executed++;
			}));
	}

	for (const auto& result : results)
		ASSERT_TRUE(finishes_in_time(result));

	ASSERT_EQ(executed.load(), task_count);
}

TEST_F(test_sync_thread_pool, single_worker_runs_tasks_in_order_they_were_added)
{
	std::vector<int> order;
	sync_thread_pool pool(1);
	busy_worker busy(pool);
	ASSERT_TRUE(busy.is_running());
	pool.add_task([&order]()
		{
			order.emplace_back(1);
		});
	pool.add_task([&order]()
		{
			order.emplace_back(2);
		});
	auto last = pool.add_waitable_task([&order]()
		{
			order.emplace_back(3);
		});

	busy.release();

	ASSERT_TRUE(finishes_in_time(last));
	ASSERT_EQ(order, (std::vector<int>{ 1, 2, 3 }));
}

TEST_F(test_sync_thread_pool, workers_run_tasks_at_same_time)
{
	std::promise<void> first_started;
	std::promise<void> second_started;
	auto first_started_future = first_started.get_future().share();
	auto second_started_future = second_started.get_future().share();
	sync_thread_pool pool(2);

	auto first = pool.add_waitable_task([&first_started, second_started_future]()
		{
			first_started.set_value();
			return second_started_future.wait_for(wait_timeout) == std::future_status::ready;
		});
	auto second = pool.add_waitable_task([&second_started, first_started_future]()
		{
			second_started.set_value();
			return first_started_future.wait_for(wait_timeout) == std::future_status::ready;
		});

	ASSERT_TRUE(first.get());
	ASSERT_TRUE(second.get());
}

TEST_F(test_sync_thread_pool, size_counts_tasks_no_worker_has_taken)
{
	sync_thread_pool pool(1);
	busy_worker busy(pool);
	ASSERT_TRUE(busy.is_running());

	pool.add_task([]()
		{
		});
	pool.add_task([]()
		{
		});

	ASSERT_EQ(pool.size(), size_t{ 2 });
}

TEST_F(test_sync_thread_pool, clear_drops_queued_tasks)
{
	sync_thread_pool pool(1);
	busy_worker busy(pool);
	ASSERT_TRUE(busy.is_running());
	auto dropped = pool.add_waitable_task([]()
		{
			return 5;
		});

	pool.clear();

	ASSERT_EQ(pool.size(), size_t{ 0 });
	ASSERT_THROW(dropped.get(), std::future_error);
}

TEST_F(test_sync_thread_pool, destructor_runs_every_queued_task)
{
	constexpr int task_count = 10;
	std::atomic<int> executed = 0;
	auto pool = std::make_unique<sync_thread_pool>(1);
	auto busy = std::make_unique<busy_worker>(*pool);
	ASSERT_TRUE(busy->is_running());
	for (int task_index = 0; task_index < task_count; task_index++)
	{
		pool->add_task([&executed]()
			{
				executed++;
			});
	}

	auto destroyed = std::async(std::launch::async, [&pool]()
		{
			pool.reset();
		});
	const auto status_while_busy = destroyed.wait_for(50ms);
	busy->release();

	ASSERT_EQ(status_while_busy, std::future_status::timeout);
	ASSERT_TRUE(finishes_in_time(destroyed));
	ASSERT_EQ(executed.load(), task_count);
}

TEST_F(test_sync_thread_pool, waiting_worker_stops_when_its_thread_is_destroyed)
{
	exposed_pool pool(1);
	busy_worker busy(pool);
	ASSERT_TRUE(busy.is_running());
	auto added_workers = pool._add_workers(1);
	auto task_of_added_worker = pool.add_waitable_task([]()
		{
		});
	ASSERT_TRUE(finishes_in_time(task_of_added_worker));

	auto destroyed = std::async(std::launch::async, [&added_workers]()
		{
			added_workers.clear();
		});
	const bool stopped = finishes_in_time(destroyed);
	if (!stopped)
	{
		pool.add_task([]()
			{
			});
	}

	ASSERT_TRUE(stopped);
}

TEST_F(test_sync_thread_pool, task_is_built_from_lvalue_callable)
{
	int calls = 0;
	auto count = [&calls]()
	{
		++calls;
	};

	sync_thread_pool::task work(count);
	work();

	ASSERT_EQ(calls, 1);
}

TEST_F(test_sync_thread_pool, task_keeps_copy_of_constant_lvalue_callable)
{
	int copies = 0;
	const copy_counting_task source(copies);

	sync_thread_pool::task work(source);
	work();

	ASSERT_EQ(copies, 1);
}

TEST_F(test_sync_thread_pool, packaged_task_without_state_is_rejected)
{
	sync_thread_pool pool(1);

	ASSERT_THROW(pool.add_task(std::packaged_task<void()>{}), std::future_error);
}

TEST_F(test_sync_thread_pool, exception_from_copy_of_task_leaves_add_task)
{
	sync_thread_pool pool(worker_count);
	throwing_copy_task task;

	ASSERT_THROW(pool.add_task(task), std::runtime_error);
}

TEST_F(test_sync_thread_pool, exception_from_copy_of_task_leaves_add_waitable_task)
{
	sync_thread_pool pool(worker_count);
	throwing_copy_task task;

	ASSERT_THROW(std::ignore = pool.add_waitable_task(task), std::runtime_error);
}

TEST_F(test_sync_thread_pool, add_workers_may_throw)
{
	static_assert(!noexcept(std::declval<exposed_pool&>()._add_workers(worker_count)));
}

TEST_F(test_sync_thread_pool, task_running_at_destruction_may_wait_for_task_it_queues)
{
	for (int round = 0; round < 10; round++)
	{
		auto pool = std::make_unique<sync_thread_pool>(2);
		std::promise<std::shared_future<void>> destruction;
		std::promise<void> started;
		auto follow_up_finished = pool->add_waitable_task([&owner = *pool, &started, destroyed = destruction.get_future().share()]()
			{
				started.set_value();
				std::ignore = destroyed.get().wait_for(50ms);
				return finishes_in_time(owner.add_waitable_task([]()
					{
					}));
			});
		ASSERT_TRUE(finishes_in_time(started.get_future()));

		std::promise<void> destroyed;
		destruction.set_value(destroyed.get_future().share());
		pool.reset();
		destroyed.set_value();

		ASSERT_TRUE(follow_up_finished.get());
	}
}

TEST_F(test_sync_thread_pool, tasks_that_cannot_be_stored_or_called_are_rejected)
{
	const auto move_only = [owned = std::unique_ptr<int>()]()
	{
	};
	using move_only_task = std::remove_const_t<decltype(move_only)>;

	static_assert(accepts_task<move_only_task>);
	static_assert(!accepts_task<move_only_task&>);
	static_assert(!accepts_task<rvalue_only_task>);
	static_assert(accepts_task<lvalue_only_task>);
}

TEST_F(test_sync_thread_pool, packaged_task_with_result_but_without_task_is_rejected)
{
	sync_thread_pool pool(1);

	ASSERT_THROW(pool.add_task(std::packaged_task<int()>{}), std::future_error);
}

TEST_F(test_sync_thread_pool, packaged_task_that_has_already_run_does_not_end_worker)
{
	sync_thread_pool pool(1);
	std::packaged_task<void()> finished_task([]()
		{
		});
	finished_task();

	pool.add_task(std::move(finished_task));
	auto next_task = pool.add_waitable_task([]()
		{
			return 5;
		});

	ASSERT_EQ(next_task.get(), 5);
}

TEST_F(test_sync_thread_pool, task_that_cannot_be_queued_is_destroyed_outside_lock_of_pool)
{
	sync_thread_pool pool(1);
	int copies = 0;
	const task_using_pool task(pool, copies);

	ASSERT_THROW(pool.add_task(task), std::runtime_error);
}

} // namespace
} // namespace framework_tests

#endif // defined(JANECEKVIT_HAS_JTHREAD)
