#include "janecekvit/thread/async.h"

#include <future>
#include <gtest/gtest.h>
#include <stdexcept>
#include <thread>
#include <tuple>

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

TEST_F(test_async, create_runs_callable_on_another_thread)
{
	auto worker_thread = async::create([]()
		{
			return std::this_thread::get_id();
		});

	ASSERT_NE(worker_thread.get(), std::this_thread::get_id());
}

TEST_F(test_async, create_passes_arguments_and_gives_result_of_callable)
{
	auto result = async::create([](int first, int second)
		{
			return first + second;
		},
		10, 15);

	ASSERT_EQ(result.get(), 25);
}

TEST_F(test_async, exception_from_copy_of_task_leaves_create)
{
	throwing_copy_task task;

	ASSERT_THROW(std::ignore = async::create(task), std::runtime_error);
}

} // namespace
} // namespace framework_tests
