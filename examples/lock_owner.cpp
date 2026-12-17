#include "janecekvit/synchronization/lock_owner.h"

#include "examples.h"

#include <iostream>

using namespace janecekvit::synchronization;

void examples::run_lock_owner()
{
	lock_owner_runtime<> account_lock;
	int balance = 0;

	lock_tracking_runtime::set_logging_callback([](const lock_information& information, const void*)
		{
			std::cout << "lock taken at line " << information.Location.line() << '\n';
		});
	lock_tracking_runtime::enable_tracking();

	{
		const auto writer = account_lock.exclusive();
		balance += 100;
		std::cout << "writer holds the lock: " << std::boolalpha << account_lock.get_exclusive_lock_details().has_value() << '\n';
	}

	{
		const auto first_reader = account_lock.concurrent();
		const auto second_reader = account_lock.concurrent();
		std::cout << "balance " << balance << " read by " << account_lock.get_concurrent_lock_details().size() << " readers\n";
	}

	lock_tracking_runtime::disable_tracking();
	lock_tracking_runtime::clear_logging_callback();

	{
		const auto untracked = account_lock.exclusive();
		std::cout << "tracking is off, lock recorded: " << account_lock.get_exclusive_lock_details().has_value() << '\n';
	}
}
