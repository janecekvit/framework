#include "janecekvit/synchronization/atomic_concurrent.h"
#include "janecekvit/utility/finally.h"

#include <chrono>
#include <future>
#include <gtest/gtest.h>
#include <latch>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace janecekvit::synchronization;

namespace framework_tests
{
namespace
{
constexpr std::chrono::seconds wait_timeout(10);

template <class _Owner>
concept opens_writer = requires(_Owner& owner) {
	owner.writer();
};

template <class _Policy>
::testing::AssertionResult concurrent_updates_keep_every_increment()
{
	constexpr int thread_count = 8;
	constexpr int increments_per_thread = 2000;

	atomic_concurrent::resource_owner<int, _Policy> counter(0);
	std::latch start_gate(thread_count);
	{
		std::vector<std::jthread> workers;
		workers.reserve(thread_count);
		for (int worker_index = 0; worker_index < thread_count; worker_index++)
		{
			workers.emplace_back([&]()
				{
					start_gate.arrive_and_wait();
					for (int increment = 0; increment < increments_per_thread; increment++)
						counter.update([](int& value)
							{
								value++;
							});
				});
		}
	}

	const int total = *counter.read();
	if (total != thread_count * increments_per_thread)
		return ::testing::AssertionFailure() << "total " << total << " instead of " << thread_count * increments_per_thread;

	return ::testing::AssertionSuccess();
}

template <class _Policy>
::testing::AssertionResult throwing_update_publishes_nothing()
{
	atomic_concurrent::resource_owner<std::vector<int>, _Policy> owner(std::vector<int>{ 1, 2 });
	const auto before = owner.read();

	try
	{
		owner.update([](std::vector<int>& numbers)
			{
				numbers.emplace_back(3);
				if (numbers.size() == 3)
					throw std::runtime_error("rejected");
			});
		return ::testing::AssertionFailure() << "update did not rethrow";
	}
	catch (const std::runtime_error&)
	{
	}

	if (owner.read() != before)
		return ::testing::AssertionFailure() << "a throwing update published a new snapshot";

	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(4);
		});
	if (*owner.read() != std::vector<int>{ 1, 2, 4 })
		return ::testing::AssertionFailure() << "the owner did not accept an update after a throwing one";

	return ::testing::AssertionSuccess();
}

class writer_on_unwind
{
public:
	explicit writer_on_unwind(atomic_concurrent::resource_owner<int>& owner)
		: _owner(owner)
	{
	}

	writer_on_unwind(const writer_on_unwind&) = delete;
	writer_on_unwind(writer_on_unwind&&) = delete;
	writer_on_unwind& operator=(const writer_on_unwind&) = delete;
	writer_on_unwind& operator=(writer_on_unwind&&) = delete;

	~writer_on_unwind()
	{
		auto handle = _owner.writer();
		*handle = 7;
	}

private:
	atomic_concurrent::resource_owner<int>& _owner;
};
} // namespace

class test_atomic_concurrent : public ::testing::Test
{
};

TEST_F(test_atomic_concurrent, ReaderKeepsItsSnapshotAfterUpdate)
{
	atomic_concurrent::vector<int> owner(std::vector<int>{ 1, 2, 3 });
	const auto snapshot = owner.read();

	owner.update([](std::vector<int>& numbers)
		{
			numbers.emplace_back(4);
		});

	ASSERT_EQ(*snapshot, (std::vector<int>{ 1, 2, 3 }));
	ASSERT_EQ(*owner.read(), (std::vector<int>{ 1, 2, 3, 4 }));
}

TEST_F(test_atomic_concurrent, UpdateReturnsThePublishedSnapshot)
{
	atomic_concurrent::resource_owner<int, atomic_concurrent::optimistic> owner(5);

	const auto published = owner.update([](int& value)
		{
			value *= 2;
		});

	ASSERT_EQ(published, owner.read());
	ASSERT_EQ(*published, 10);
}

TEST_F(test_atomic_concurrent, SingleWriterUpdatesKeepEveryIncrement)
{
	ASSERT_TRUE(concurrent_updates_keep_every_increment<atomic_concurrent::single_writer>());
}

TEST_F(test_atomic_concurrent, OptimisticUpdatesKeepEveryIncrement)
{
	ASSERT_TRUE(concurrent_updates_keep_every_increment<atomic_concurrent::optimistic>());
}

TEST_F(test_atomic_concurrent, SingleWriterThrowingUpdatePublishesNothing)
{
	ASSERT_TRUE(throwing_update_publishes_nothing<atomic_concurrent::single_writer>());
}

TEST_F(test_atomic_concurrent, OptimisticThrowingUpdatePublishesNothing)
{
	ASSERT_TRUE(throwing_update_publishes_nothing<atomic_concurrent::optimistic>());
}

TEST_F(test_atomic_concurrent, WriterPublishesOnScopeExit)
{
	atomic_concurrent::unordered_map<int, int> owner;
	const auto before = owner.read();
	{
		auto handle = owner.writer();
		handle->emplace(1, 10);
		handle->emplace(2, 20);
		ASSERT_TRUE(owner.read()->empty());
	}

	ASSERT_TRUE(before->empty());
	ASSERT_EQ(owner.read()->size(), 2u);
	ASSERT_EQ(owner.read()->at(2), 20);
}

TEST_F(test_atomic_concurrent, WriterDiscardsCopyWhenExceptionUnwinds)
{
	atomic_concurrent::resource_owner<int> owner(1);

	ASSERT_THROW(
		{
			auto handle = owner.writer();
			*handle = 2;
			throw std::runtime_error("abandon the edit");
		},
		std::runtime_error);

	ASSERT_EQ(*owner.read(), 1);
	owner.update([](int& value)
		{
			value = 3;
		});
	ASSERT_EQ(*owner.read(), 3);
}

TEST_F(test_atomic_concurrent, WriterOpenedDuringUnwindingPublishesOnNormalExit)
{
	atomic_concurrent::resource_owner<int> owner(1);

	ASSERT_THROW(
		{
			writer_on_unwind unwinding_guard(owner);
			throw std::runtime_error("unwind");
		},
		std::runtime_error);

	ASSERT_EQ(*owner.read(), 7);
}

TEST_F(test_atomic_concurrent, ReaderProceedsWhileWriterHandleIsHeld)
{
	atomic_concurrent::resource_owner<int> owner(1);
	std::promise<void> writer_opened;
	auto writer_opened_future = writer_opened.get_future();
	std::latch release_writer(1);

	std::jthread writer_thread([&]()
		{
			auto handle = owner.writer();
			*handle = 2;
			writer_opened.set_value();
			release_writer.wait();
		});
	std::future<int> reader_result;
	auto release_guard = janecekvit::utility::make_finally([&]()
		{
			release_writer.count_down();
		});

	ASSERT_EQ(writer_opened_future.wait_for(wait_timeout), std::future_status::ready);
	reader_result = std::async(std::launch::async, [&]()
		{
			return *owner.read();
		});
	ASSERT_EQ(reader_result.wait_for(wait_timeout), std::future_status::ready);
	ASSERT_EQ(reader_result.get(), 1);
}

TEST_F(test_atomic_concurrent, OnlySingleWriterOpensWriterHandle)
{
	using single_writer_owner = atomic_concurrent::resource_owner<int, atomic_concurrent::single_writer>;
	using optimistic_owner = atomic_concurrent::resource_owner<int, atomic_concurrent::optimistic>;

	ASSERT_TRUE(opens_writer<single_writer_owner>);
	ASSERT_FALSE(opens_writer<optimistic_owner>);
}

} // namespace framework_tests
