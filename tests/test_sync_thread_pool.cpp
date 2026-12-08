#include "janecekvit/thread/sync_thread_pool.h"

#include <future>
#include <gtest/gtest.h>
#include <list>
#include <stdexcept>
#include <string>
#include <utility>

using namespace janecekvit::thread;

#if defined(JANECEKVIT_HAS_JTHREAD)

namespace framework_tests
{
namespace
{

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
} // namespace

constexpr const size_t thread_size = 4;
class test_sync_thread_pool : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}
	void TearDown() override
	{
	}
};

TEST_F(test_sync_thread_pool, PoolSize)
{
	sync_thread_pool pool(thread_size);
	ASSERT_EQ(pool.pool_size(), thread_size);
}

TEST_F(test_sync_thread_pool, Size)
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

TEST_F(test_sync_thread_pool, AddTask)
{
	std::atomic<int> counter = 0;
	{
		sync_thread_pool pool(thread_size);

		std::packaged_task<void()> task([&counter]()
			{
				counter++;
			});

		pool.add_task(std::move(task));
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, AddTaskLambda)
{
	std::atomic<int> counter = 0;
	{
		sync_thread_pool pool(thread_size);
		pool.add_task([&counter]()
			{
				counter++;
			});
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	ASSERT_EQ(counter, 1);
}

TEST_F(test_sync_thread_pool, AddWaitableTask)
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

TEST_F(test_sync_thread_pool, AddWaitableTaskWithResult)
{
	sync_thread_pool pool(thread_size);
	auto result = pool.add_waitable_task(std::packaged_task<int()>([]()
		{
			return 5;
		}));
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, AddWaitableTaskWithResultLambda)
{
	sync_thread_pool pool(thread_size);
	auto result = pool.add_waitable_task([]()
		{
			return 5;
		});
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_sync_thread_pool, AddWaitableTaskException)
{
	sync_thread_pool pool(thread_size);
	std::packaged_task<void()> task([]()
		{
			throw std::exception();
		});

	auto result = pool.add_waitable_task(std::move(task));
	ASSERT_THROW(result.get(), std::exception);
}

TEST_F(test_sync_thread_pool, AddMultipleTasks)
{
	constexpr int task_count = 1000;
	std::atomic<int> counter = 0;

	sync_thread_pool pool(thread_size);
	std::list<std::future<void>> results;

	for (size_t i = 0; i < task_count; i++)
	{
		results.emplace_back(pool.add_waitable_task(([&]()
			{
				counter++;
			})));
	}

	for (auto& result : results)
		result.wait();
	ASSERT_EQ(counter, task_count);
}

TEST_F(test_sync_thread_pool, AddTaskExceptionKeepsWorkerAlive)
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

TEST_F(test_sync_thread_pool, AddTaskPropagatesExceptionFromTaskCopy)
{
	sync_thread_pool pool(thread_size);
	throwing_copy_task task;
	ASSERT_THROW(pool.add_task(task), std::runtime_error);
}

TEST_F(test_sync_thread_pool, AddWaitableTaskPropagatesExceptionFromTaskCopy)
{
	sync_thread_pool pool(thread_size);
	throwing_copy_task task;
	ASSERT_THROW((void) pool.add_waitable_task(task), std::runtime_error);
}

TEST_F(test_sync_thread_pool, AddWorkersMayThrow)
{
	ASSERT_FALSE(noexcept(std::declval<exposed_pool&>()._add_workers(thread_size)));
}
} // namespace framework_tests

#endif // defined(JANECEKVIT_HAS_JTHREAD)
