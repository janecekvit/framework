#include "janecekvit/thread/sync_thread_pool.h"

#include <atomic>
#include <chrono>
#include <exception>
#include <future>
#include <gtest/gtest.h>
#include <list>
#include <stdexcept>
#include <type_traits>
#include <utility>

using namespace janecekvit::thread;
using namespace std::chrono_literals;

#if defined(JANECEKVIT_HAS_JTHREAD)

namespace framework_tests
{
namespace
{
constexpr size_t thread_size = 4;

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

struct exposed_pool : sync_thread_pool
{
	using sync_thread_pool::_add_workers;
	using sync_thread_pool::sync_thread_pool;
};

class test_sync_thread_pool : public ::testing::Test
{
};

TEST_F(test_sync_thread_pool, pool_size)
{
	sync_thread_pool pool(thread_size);
	ASSERT_EQ(pool.pool_size(), thread_size);
}

TEST_F(test_sync_thread_pool, size)
{
	std::promise<void> promise;
	auto future = promise.get_future().share();

	sync_thread_pool pool(thread_size);
	pool.add_task(std::packaged_task<void()>([future]
		{
			future.wait();
		}));

	pool.add_task(std::packaged_task<void()>([future]
		{
			future.wait();
		}));

	const auto queued = pool.size();
	promise.set_value();

	ASSERT_LE(queued, size_t{ 2 });
}

TEST_F(test_sync_thread_pool, add_task)
{
	std::atomic<int> counter = 0;
	{
		sync_thread_pool pool(thread_size);

		std::packaged_task<void()> task([&counter]()
			{
				counter++;
			});

		pool.add_task(std::move(task));
	}
	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, add_task_lambda)
{
	std::atomic<int> counter = 0;
	{
		sync_thread_pool pool(thread_size);
		pool.add_task([&counter]()
			{
				counter++;
			});
	}
	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, add_waitable_task)
{
	std::atomic<int> counter = 0;
	sync_thread_pool pool(thread_size);

	auto result = pool.add_waitable_task(std::packaged_task<void()>([&counter]
		{
			counter++;
		}));

	result.wait();
	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, add_waitable_task_with_result)
{
	sync_thread_pool pool(thread_size);
	auto result = pool.add_waitable_task(std::packaged_task<int()>([]()
		{
			return 5;
		}));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, add_waitable_task_with_result_lambda)
{
	sync_thread_pool pool(thread_size);
	auto result = pool.add_waitable_task([]()
		{
			return 5;
		});
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, add_waitable_task_exception)
{
	sync_thread_pool pool(thread_size);
	std::packaged_task<void()> task([]()
		{
			throw std::exception();
		});

	auto result = pool.add_waitable_task(std::move(task));
	ASSERT_THROW(result.get(), std::exception);
}

TEST_F(test_sync_thread_pool, add_multiple_tasks)
{
	constexpr int task_count = 1000;
	std::atomic<int> counter = 0;

	sync_thread_pool pool(thread_size);
	std::list<std::future<void>> results;

	for (int i = 0; i < task_count; i++)
	{
		results.emplace_back(pool.add_waitable_task([&counter]()
			{
				counter++;
			}));
	}

	for (auto& result : results)
		result.wait();
	ASSERT_EQ(counter, task_count);
}

TEST_F(test_sync_thread_pool, add_task_exception_keeps_worker_alive)
{
	std::atomic<int> counter = 0;
	{
		sync_thread_pool pool(1);
		pool.add_task([]()
			{
				throw std::runtime_error("task failure");
			});
		pool.add_task([&counter]()
			{
				counter++;
			});
	}

	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, add_task_propagates_exception_from_task_copy)
{
	sync_thread_pool pool(thread_size);
	throwing_copy_task task;
	ASSERT_THROW(pool.add_task(task), std::runtime_error);
}

TEST_F(test_sync_thread_pool, add_waitable_task_propagates_exception_from_task_copy)
{
	sync_thread_pool pool(thread_size);
	throwing_copy_task task;
	ASSERT_THROW(static_cast<void>(pool.add_waitable_task(task)), std::runtime_error);
}

TEST_F(test_sync_thread_pool, pool_without_workers_is_rejected)
{
	ASSERT_THROW(sync_thread_pool pool(0), std::invalid_argument);
}

TEST_F(test_sync_thread_pool, size_does_not_convert_to_pool)
{
	const bool converts = std::is_convertible_v<size_t, sync_thread_pool>;
	ASSERT_FALSE(converts);
}

TEST_F(test_sync_thread_pool, clear_drops_queued_tasks)
{
	std::promise<void> started;
	std::promise<void> release;
	auto released = release.get_future().share();

	sync_thread_pool pool(1);
	auto running = pool.add_waitable_task([&started, released]
		{
			started.set_value();
			released.wait();
		});
	const auto started_status = started.get_future().wait_for(10s);

	auto dropped = pool.add_waitable_task([]
		{
			return 5;
		});
	pool.clear();
	const auto queued = pool.size();
	release.set_value();

	ASSERT_EQ(started_status, std::future_status::ready);
	ASSERT_EQ(queued, size_t{ 0 });
	ASSERT_THROW(dropped.get(), std::future_error);
	ASSERT_EQ(running.wait_for(10s), std::future_status::ready);
}

TEST_F(test_sync_thread_pool, add_workers_may_throw)
{
	ASSERT_FALSE(noexcept(std::declval<exposed_pool&>()._add_workers(thread_size)));
}
} // namespace
} // namespace framework_tests

#endif // defined(JANECEKVIT_HAS_JTHREAD)
