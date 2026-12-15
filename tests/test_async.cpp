#include "janecekvit/thread/async.h"

#include <atomic>
#include <exception>
#include <future>
#include <gtest/gtest.h>
#include <stdexcept>

using namespace janecekvit::thread;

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

class test_async : public ::testing::Test
{
};

TEST_F(test_async, create)
{
	std::atomic<int> counter = 0;
	auto result = async::create([&counter]()
		{
			counter++;
		});

	result.get();
	ASSERT_EQ(counter, 1);
}

TEST_F(test_async, create_with_parameter)
{
	std::atomic<int> counter = 0;
	auto result = async::create([&counter](int value)
		{
			counter = value;
		},
		5);

	result.get();
	ASSERT_EQ(counter, 5);
}

TEST_F(test_async, create_with_result)
{
	auto result = async::create([]()
		{
			return 5;
		});
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, create_with_result_and_param)
{
	auto result = async::create([](int value)
		{
			return value;
		},
		10);
	ASSERT_EQ(result.get(), 10);
}

TEST_F(test_async, create_with_result_and_two_params)
{
	auto result = async::create([](int first, int second)
		{
			return first + second;
		},
		10, 15);
	ASSERT_EQ(result.get(), 25);
}

TEST_F(test_async, create_with_exception)
{
	auto task([]()
		{
			throw std::exception();
		});

	auto result = async::create(std::move(task));
	ASSERT_THROW(result.get(), std::exception);
}

TEST_F(test_async, create_propagates_exception_from_task_copy)
{
	throwing_copy_task task;
	ASSERT_THROW(static_cast<void>(async::create(task)), std::runtime_error);
}

} // namespace
} // namespace framework_tests
