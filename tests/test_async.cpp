#include "janecekvit/thread/async.h"

#include <future>
#include <gtest/gtest.h>
#include <iostream>
#include <stdexcept>
#include <string>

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
} // namespace

class test_async : public ::testing::Test
{
protected:
	void SetUp() override
	{
	}
	void TearDown() override
	{
	}
};

TEST_F(test_async, Create)
{
	std::atomic<int> counter = 0;
	auto result = async::create([&counter]()
		{
			counter++;
		});

	result.get();
	ASSERT_EQ(counter, 1);
}

TEST_F(test_async, CreateWithParameter)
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

TEST_F(test_async, CreateWithResult)
{
	auto result = async::create([]()
		{
			return 5;
		});
	ASSERT_EQ(result.get(), 5);
}

TEST_F(test_async, CreateWithResultAndParam)
{
	auto result = async::create([](int value)
		{
			return value;
		},
		10);
	ASSERT_EQ(result.get(), 10);
}

TEST_F(test_async, CreateWithResultAndTwoParams)
{
	auto result = async::create([](int first, int second)
		{
			return first + second;
		},
		10, 15);
	ASSERT_EQ(result.get(), 25);
}

TEST_F(test_async, CreateWithException)
{
	auto task([]()
		{
			throw std::exception();
		});

	auto result = async::create(std::move(task));
	ASSERT_THROW(result.get(), std::exception);
}

TEST_F(test_async, CreatePropagatesExceptionFromTaskCopy)
{
	throwing_copy_task task;
	ASSERT_THROW((void) async::create(task), std::runtime_error);
}

} // namespace framework_tests
