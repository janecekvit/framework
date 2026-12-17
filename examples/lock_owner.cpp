#include "janecekvit/synchronization/lock_owner.h"

#include "examples.h"

#include <iostream>
#include <mutex>
#include <thread>

using namespace janecekvit::synchronization;

namespace
{
template <class _Owner>
concept records_locks = requires(const _Owner& owner) { owner.get_exclusive_lock_details(); };

template <class _Owner>
concept has_readers = requires(const _Owner& owner) { owner.concurrent(); };

static_assert(!records_locks<lock_owner_release<>>);
static_assert(records_locks<lock_owner_debug<>>);
static_assert(records_locks<lock_owner_runtime<>>);
static_assert(has_readers<lock_owner_debug<>>);
static_assert(!has_readers<lock_owner_debug<std::mutex>>);

void lock_without_tracking()
{
	lock_owner_release<> account_lock;
	int balance = 0;

	{
		const auto writer = account_lock.exclusive();
		balance += 100;
	}

	const auto reader = account_lock.concurrent();
	std::cout << "lock_owner_release: balance " << balance << ", no lock details exist, smaller than lock_owner_debug: " << (sizeof(lock_owner_release<>) < sizeof(lock_owner_debug<>)) << '\n';
}

void lock_with_tracking_always_on()
{
	lock_owner_debug<> account_lock;

	{
		const auto writer = account_lock.exclusive();
		const auto details = account_lock.get_exclusive_lock_details();
		std::cout << "lock_owner_debug: writer recorded at line " << details->Location.line() << ", taken by this thread: " << (details->ThreadId == std::this_thread::get_id()) << '\n';
	}

	const auto first_reader = account_lock.concurrent();
	const auto second_reader = account_lock.concurrent();
	std::cout << "lock_owner_debug: readers recorded: " << account_lock.get_concurrent_lock_details().size() << ", writer recorded: " << account_lock.get_exclusive_lock_details().has_value() << '\n';
}

void lock_with_tracking_switched_at_run_time()
{
	lock_owner_runtime<> account_lock;

	{
		const auto untracked = account_lock.exclusive();
		std::cout << "lock_owner_runtime, tracking off: writer recorded: " << account_lock.get_exclusive_lock_details().has_value() << '\n';
	}

	lock_tracking_runtime::set_logging_callback([](const lock_information& information, const void*)
		{
			std::cout << "  callback: lock taken at line " << information.Location.line() << '\n';
		});
	lock_tracking_runtime::enable_tracking();

	{
		const auto tracked = account_lock.exclusive();
		std::cout << "lock_owner_runtime, tracking on: writer recorded: " << account_lock.get_exclusive_lock_details().has_value() << '\n';
	}

	lock_tracking_runtime::disable_tracking();
	lock_tracking_runtime::clear_logging_callback();
}

void lock_a_plain_mutex()
{
	lock_owner_debug<std::mutex> queue_lock;
	const auto writer = queue_lock.exclusive();
	std::cout << "lock_owner_debug<std::mutex>: exclusive locks only, writer recorded: " << queue_lock.get_exclusive_lock_details().has_value() << '\n';
}

void lock_with_the_alias_of_this_build()
{
	std::cout << "lock_owner of this build records locks: " << records_locks<lock_owner<>> << '\n';
}
} // namespace

void examples::run_lock_owner()
{
	std::cout << std::boolalpha;

	lock_without_tracking();
	lock_with_tracking_always_on();
	lock_with_tracking_switched_at_run_time();
	lock_a_plain_mutex();
	lock_with_the_alias_of_this_build();
}
