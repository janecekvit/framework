#include "janecekvit/storage/resource_wrapper.h"

#include <cstddef>
#include <exception>
#include <functional>
#include <gtest/gtest.h>
#include <memory>
#include <new>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace janecekvit;

namespace framework_tests
{
namespace
{
using numbers = std::vector<int>;
using pointer_deleter = std::function<void(int*&)>;
using exception_callback = std::function<void(const std::exception&)>;
using pointer_wrapper = storage::resource_wrapper<int*>;
using reporting_wrapper = storage::resource_wrapper<int*, pointer_deleter, exception_callback>;

struct record
{
	int value = 0;
};

struct move_only
{
	int value = 0;

	explicit move_only(int initial)
		: value(initial)
	{
	}

	move_only(const move_only&) = delete;
	move_only(move_only&&) = default;
	move_only& operator=(const move_only&) = delete;
	move_only& operator=(move_only&&) = default;
	~move_only() = default;
};

struct counted
{
	int* copies = nullptr;
	int* moves = nullptr;

	counted(int& copy_counter, int& move_counter)
		: copies(&copy_counter)
		, moves(&move_counter)
	{
	}

	counted(const counted& other)
		: copies(other.copies)
		, moves(other.moves)
	{
		++*copies;
	}

	counted(counted&& other) noexcept
		: copies(other.copies)
		, moves(other.moves)
	{
		++*moves;
	}

	counted& operator=(const counted&) = delete;
	counted& operator=(counted&&) = delete;
	~counted() = default;
};

struct counted_callback
{
	int* copies = nullptr;

	counted_callback() = default;

	explicit counted_callback(int& copy_counter)
		: copies(&copy_counter)
	{
	}

	counted_callback(const counted_callback& other)
		: copies(other.copies)
	{
		++*copies;
	}

	counted_callback(counted_callback&&) noexcept = default;
	counted_callback& operator=(const counted_callback&) = default;
	counted_callback& operator=(counted_callback&&) noexcept = default;
	~counted_callback() = default;

	void operator()(const std::exception&) const
	{
	}
};

struct callback_with_throwing_move
{
	callback_with_throwing_move() = default;
	callback_with_throwing_move(const callback_with_throwing_move&) = default;

	callback_with_throwing_move(callback_with_throwing_move&&) noexcept(false)
	{
	}

	callback_with_throwing_move& operator=(const callback_with_throwing_move&) = default;

	callback_with_throwing_move& operator=(callback_with_throwing_move&&) noexcept(false)
	{
		return *this;
	}

	~callback_with_throwing_move() = default;

	void operator()(const std::exception&) const
	{
	}
};

struct deleter_with_throwing_move_assignment
{
	deleter_with_throwing_move_assignment() = default;
	deleter_with_throwing_move_assignment(const deleter_with_throwing_move_assignment&) = default;
	deleter_with_throwing_move_assignment(deleter_with_throwing_move_assignment&&) noexcept = default;
	deleter_with_throwing_move_assignment& operator=(const deleter_with_throwing_move_assignment&) = default;

	deleter_with_throwing_move_assignment& operator=(deleter_with_throwing_move_assignment&&) noexcept(false)
	{
		return *this;
	}

	~deleter_with_throwing_move_assignment() = default;

	void operator()(int*&) const
	{
	}
};

struct callback_moved_only_by_throwing_constructor
{
	callback_moved_only_by_throwing_constructor() = default;
	callback_moved_only_by_throwing_constructor(const callback_moved_only_by_throwing_constructor&) = default;

	callback_moved_only_by_throwing_constructor(callback_moved_only_by_throwing_constructor&&) noexcept(false)
	{
	}

	callback_moved_only_by_throwing_constructor& operator=(const callback_moved_only_by_throwing_constructor&) = delete;
	callback_moved_only_by_throwing_constructor& operator=(callback_moved_only_by_throwing_constructor&&) = delete;
	~callback_moved_only_by_throwing_constructor() = default;

	void operator()(const std::exception&) const
	{
	}
};

struct allocation_refused_on_request
{
	static inline bool refused = false;
	int value = 0;

	static void* operator new(std::size_t size)
	{
		if (refused)
			throw std::bad_alloc();

		return ::operator new(size);
	}

	static void operator delete(void* released) noexcept
	{
		::operator delete(released);
	}
};

template <class _Resource>
void leave(_Resource&)
{
}

[[nodiscard]] auto counting_reports(int& reports)
{
	return [&reports](const std::exception&)
	{
		++reports;
	};
}

[[nodiscard]] auto recording_release(numbers& released)
{
	return [&released](int& value)
	{
		released.emplace_back(value);
	};
}

void fail_to_release(int*&)
{
	throw std::runtime_error("release failed");
}

pointer_deleter counting_deleter(int& calls)
{
	return [&calls](int*& pointer)
	{
		delete pointer;
		pointer = nullptr;
		++calls;
	};
}

class limited_copies_deleter
{
public:
	limited_copies_deleter(std::vector<int>& released, int& copies_left) noexcept
		: _released(&released)
		, _copies_left(&copies_left)
	{
	}

	limited_copies_deleter(const limited_copies_deleter& other)
		: _released(other._released)
		, _copies_left(other._copies_left)
	{
		if (--*_copies_left < 0)
			throw std::runtime_error("copy");
	}

	limited_copies_deleter(limited_copies_deleter&&) noexcept = default;
	limited_copies_deleter& operator=(const limited_copies_deleter&) = default;
	limited_copies_deleter& operator=(limited_copies_deleter&&) noexcept = default;
	~limited_copies_deleter() = default;

	void operator()(int& resource) const
	{
		_released->emplace_back(resource);
	}

private:
	std::vector<int>* _released;
	int* _copies_left;
};

struct comparable_text : public std::string
{
	bool operator==(const char* text) const
	{
		return compare(text) == 0;
	}
};

class nullable_handle
{
public:
	nullable_handle(std::nullptr_t = nullptr) noexcept
	{
	}

	bool operator==(const nullable_handle&) const = default;

private:
	int _value = 0;
};

struct file_name
{
	file_name(const char* characters)
		: text(characters)
	{
	}

	bool operator==(const file_name&) const = default;

	std::string text;
};

struct mutable_range
{
	int* begin()
	{
		return &value;
	}

	int* end()
	{
		return &value + 1;
	}

	std::size_t size()
	{
		return 1;
	}

	int value = 0;
};

struct self_sharing_resource : std::enable_shared_from_this<self_sharing_resource>
{
};

class test_resource_wrapper : public ::testing::Test
{
protected:
	void TearDown() override
	{
		allocation_refused_on_request::refused = false;
	}
};

TEST_F(test_resource_wrapper, destruction_gives_resource_to_deleter_once)
{
	numbers released;
	{
		const storage::resource_wrapper<int> wrapper(5, [&released](int& value)
			{
				released.emplace_back(value);
			});

		ASSERT_TRUE(released.empty());
	}

	ASSERT_EQ(released, numbers{ 5 });
}

TEST_F(test_resource_wrapper, deleter_is_not_called_for_null_resource)
{
	int calls = 0;
	{
		const pointer_wrapper wrapper(nullptr, counting_deleter(calls));
	}

	ASSERT_EQ(calls, 0);
}

TEST_F(test_resource_wrapper, wrapper_made_from_deleter_alone_holds_default_resource)
{
	pointer_wrapper wrapper(leave<int*>);

	int* const held = wrapper;

	ASSERT_EQ(held, nullptr);
}

TEST_F(test_resource_wrapper, rvalue_resource_is_moved_into_wrapper)
{
	int copies = 0;
	int moves = 0;

	const storage::resource_wrapper<counted> wrapper(counted(copies, moves), leave<counted>);

	ASSERT_EQ(copies, 0);
	ASSERT_EQ(moves, 1);
}

TEST_F(test_resource_wrapper, lvalue_resource_is_copied_into_wrapper)
{
	int copies = 0;
	int moves = 0;
	const counted source(copies, moves);

	const storage::resource_wrapper<counted> wrapper(source, leave<counted>);

	ASSERT_EQ(copies, 1);
	ASSERT_EQ(moves, 0);
}

TEST_F(test_resource_wrapper, rvalue_resource_is_released_when_wrapper_cannot_allocate)
{
	numbers released;
	const auto record_release = [&released](allocation_refused_on_request& resource)
	{
		released.emplace_back(resource.value);
	};
	allocation_refused_on_request::refused = true;

	ASSERT_THROW(static_cast<void>(storage::resource_wrapper<allocation_refused_on_request>(allocation_refused_on_request{ 5 }, record_release)), std::bad_alloc);
	ASSERT_EQ(released, numbers{ 5 });
}

TEST_F(test_resource_wrapper, lvalue_resource_is_released_when_wrapper_cannot_allocate)
{
	numbers released;
	const auto record_release = [&released](allocation_refused_on_request& resource)
	{
		released.emplace_back(resource.value);
	};
	const allocation_refused_on_request resource{ 5 };
	allocation_refused_on_request::refused = true;

	ASSERT_THROW(static_cast<void>(storage::resource_wrapper<allocation_refused_on_request>(resource, record_release)), std::bad_alloc);
	ASSERT_EQ(released, numbers{ 5 });
}

TEST_F(test_resource_wrapper, move_only_resource_is_wrapped_and_released)
{
	int released = 0;
	{
		const storage::resource_wrapper<move_only> wrapper(move_only(77), [&released](move_only& resource)
			{
				released = resource.value;
			});
	}

	ASSERT_EQ(released, 77);
}

TEST_F(test_resource_wrapper, wrapper_of_move_only_resource_moves_but_does_not_copy)
{
	using wrapper_type = storage::resource_wrapper<move_only>;
	const bool copy_constructs = std::is_copy_constructible_v<wrapper_type>;
	const bool copy_assigns = std::is_copy_assignable_v<wrapper_type>;
	const bool move_constructs = std::is_move_constructible_v<wrapper_type>;

	ASSERT_FALSE(copy_constructs);
	ASSERT_FALSE(copy_assigns);
	ASSERT_TRUE(move_constructs);
}

TEST_F(test_resource_wrapper, types_are_deduced_from_rvalue_resource_and_deleter)
{
	auto deleter = [](int*& pointer)
	{
		delete pointer;
		pointer = nullptr;
	};
	using deleter_type = decltype(deleter);

	const auto wrapper = storage::resource_wrapper(new int(5), std::move(deleter));

	const bool deduced = std::is_same_v<decltype(wrapper), const storage::resource_wrapper<int*, deleter_type>>;
	ASSERT_TRUE(deduced);
}

TEST_F(test_resource_wrapper, resource_type_is_deduced_from_lvalue)
{
	const int value = 100;
	auto deleter = [](int& resource)
	{
		resource = 0;
	};
	using deleter_type = decltype(deleter);

	const auto wrapper = storage::resource_wrapper(value, std::move(deleter));

	const bool deduced = std::is_same_v<decltype(wrapper), const storage::resource_wrapper<int, deleter_type>>;
	ASSERT_TRUE(deduced);
}

TEST_F(test_resource_wrapper, types_are_deduced_with_exception_callback)
{
	auto deleter = [](int& resource)
	{
		resource = 0;
	};
	auto callback = [](const std::exception&)
	{
	};
	using deleter_type = decltype(deleter);
	using callback_type = decltype(callback);

	const auto wrapper = storage::resource_wrapper(100, std::move(deleter), std::move(callback));

	const bool deduced = std::is_same_v<decltype(wrapper), const storage::resource_wrapper<int, deleter_type, callback_type>>;
	ASSERT_TRUE(deduced);
}

TEST_F(test_resource_wrapper, deduced_wrapper_runs_capturing_deleter)
{
	int released = 0;
	{
		const auto wrapper = storage::resource_wrapper(5, [&released](int& value)
			{
				released = value;
			});
	}

	ASSERT_EQ(released, 5);
}

TEST_F(test_resource_wrapper, wrapper_converts_to_reference_to_resource)
{
	storage::resource_wrapper<int> wrapper(5, leave<int>);

	int& resource = wrapper;
	resource = 7;

	const int& read = std::as_const(wrapper);
	ASSERT_EQ(read, 7);
}

TEST_F(test_resource_wrapper, rvalue_wrapper_gives_resource_away)
{
	storage::resource_wrapper<numbers> wrapper(numbers{ 1, 2, 3 }, leave<numbers>);

	const numbers taken = std::move(wrapper);

	ASSERT_EQ(taken, (numbers{ 1, 2, 3 }));
}

TEST_F(test_resource_wrapper, const_wrapper_converts_to_bool_of_its_pointer)
{
	int number = 5;
	const storage::resource_wrapper<int*> filled(&number, leave<int*>);
	const storage::resource_wrapper<int*> empty(nullptr, leave<int*>);

	ASSERT_TRUE(static_cast<bool>(filled));
	ASSERT_FALSE(static_cast<bool>(empty));
}

TEST_F(test_resource_wrapper, wrapper_converts_to_bool_of_resource_that_converts_only_explicitly)
{
	const storage::resource_wrapper<std::shared_ptr<int>> filled(std::make_shared<int>(5), leave<std::shared_ptr<int>>);
	const storage::resource_wrapper<std::shared_ptr<int>> empty(nullptr, leave<std::shared_ptr<int>>);

	ASSERT_TRUE(static_cast<bool>(filled));
	ASSERT_FALSE(static_cast<bool>(empty));
}

TEST_F(test_resource_wrapper, address_of_wrapper_is_address_of_resource)
{
	storage::resource_wrapper<int> wrapper(5, leave<int>);
	int& resource = wrapper;

	ASSERT_EQ(&wrapper, std::addressof(resource));
}

TEST_F(test_resource_wrapper, arrow_reaches_member_of_struct_resource)
{
	storage::resource_wrapper<record> wrapper(record{ 5 }, leave<record>);

	wrapper->value = 7;

	ASSERT_EQ(std::as_const(wrapper)->value, 7);
}

TEST_F(test_resource_wrapper, arrow_reaches_pointee_of_pointer_resource)
{
	record target{ 5 };
	storage::resource_wrapper<record*> wrapper(&target, leave<record*>);

	wrapper->value = 7;

	ASSERT_EQ(target.value, 7);
	ASSERT_EQ(std::as_const(wrapper)->value, 7);
}

TEST_F(test_resource_wrapper, arrow_reaches_pointee_of_shared_pointer_resource)
{
	const auto target = std::make_shared<record>(record{ 5 });
	storage::resource_wrapper<std::shared_ptr<record>> wrapper(target, leave<std::shared_ptr<record>>);

	wrapper->value = 7;

	ASSERT_EQ(target->value, 7);
	ASSERT_EQ(std::as_const(wrapper)->value, 7);
}

TEST_F(test_resource_wrapper, container_resource_is_iterated_through_wrapper)
{
	const storage::resource_wrapper<numbers> wrapper(numbers{ 10, 20, 30 }, leave<numbers>);

	ASSERT_EQ(numbers(wrapper.begin(), wrapper.end()), (numbers{ 10, 20, 30 }));
	ASSERT_EQ(wrapper.size(), size_t{ 3 });
}

TEST_F(test_resource_wrapper, iterators_follow_constness_of_wrapper)
{
	using wrapper_type = storage::resource_wrapper<numbers>;

	static_assert(std::is_same_v<decltype(std::declval<wrapper_type&>().begin()), numbers::iterator>);
	static_assert(std::is_same_v<decltype(std::declval<wrapper_type&>().end()), numbers::iterator>);
	static_assert(std::is_same_v<decltype(std::declval<const wrapper_type&>().begin()), numbers::const_iterator>);
	static_assert(std::is_same_v<decltype(std::declval<const wrapper_type&>().end()), numbers::const_iterator>);
}

TEST_F(test_resource_wrapper, retrieve_gives_resource_to_accessor)
{
	const storage::resource_wrapper<numbers> wrapper(numbers{ 1, 2 }, leave<numbers>);
	numbers seen;

	wrapper.retrieve([&seen](const numbers& values)
		{
			seen = values;
		});

	ASSERT_EQ(seen, (numbers{ 1, 2 }));
}

TEST_F(test_resource_wrapper, update_changes_resource_in_place)
{
	storage::resource_wrapper<numbers> wrapper(numbers{ 1, 2 }, leave<numbers>);

	wrapper.update([](numbers& values)
		{
			values.emplace_back(3);
		});

	ASSERT_EQ(numbers(wrapper.begin(), wrapper.end()), (numbers{ 1, 2, 3 }));
}

TEST_F(test_resource_wrapper, reset_releases_resource_at_once)
{
	int calls = 0;
	pointer_wrapper wrapper(new int(5), counting_deleter(calls));

	wrapper.reset();

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, reset_leaves_null_resource)
{
	int calls = 0;
	pointer_wrapper wrapper(new int(5), counting_deleter(calls));

	wrapper.reset();

	int* const held = wrapper;
	ASSERT_EQ(held, nullptr);
}

TEST_F(test_resource_wrapper, reset_of_resource_that_is_no_pointer_releases_it_and_leaves_default_value)
{
	numbers released;
	storage::resource_wrapper<int> wrapper(5, [&released](int& value)
		{
			released.emplace_back(value);
		});

	wrapper.reset();

	const int held = wrapper;
	ASSERT_EQ(released, numbers{ 5 });
	ASSERT_EQ(held, 0);
}

TEST_F(test_resource_wrapper, resource_released_by_reset_is_not_released_again)
{
	int calls = 0;
	{
		pointer_wrapper wrapper(new int(5), counting_deleter(calls));
		wrapper.reset();
	}

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, resource_filled_after_reset_is_released)
{
	int calls = 0;
	{
		pointer_wrapper wrapper(new int(5), counting_deleter(calls));
		wrapper.reset();
		wrapper.update([](int*& pointer)
			{
				pointer = new int(7);
			});
	}

	ASSERT_EQ(calls, 2);
}

TEST_F(test_resource_wrapper, assigning_rvalue_resource_releases_previous_one)
{
	int calls = 0;
	pointer_wrapper wrapper(new int(5), counting_deleter(calls));

	wrapper = new int(10);

	ASSERT_EQ(calls, 1);
	ASSERT_EQ(*wrapper, 10);
}

TEST_F(test_resource_wrapper, assigning_lvalue_resource_releases_previous_one)
{
	int calls = 0;
	int* const next = new int(10);
	pointer_wrapper wrapper(new int(5), counting_deleter(calls));

	wrapper = next;

	ASSERT_EQ(calls, 1);
	ASSERT_EQ(*wrapper, 10);
}

TEST_F(test_resource_wrapper, copy_shares_resource_and_last_owner_releases_it)
{
	int calls = 0;
	{
		const pointer_wrapper original(new int(5), counting_deleter(calls));
		{
			const pointer_wrapper copy(original);
		}

		ASSERT_EQ(calls, 0);
	}

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, copy_assignment_releases_previous_resource_and_shares_new_one)
{
	int calls = 0;
	{
		pointer_wrapper target(new int(5), counting_deleter(calls));
		const pointer_wrapper source(new int(15), counting_deleter(calls));

		target = source;

		ASSERT_EQ(calls, 1);
		ASSERT_EQ(*target, 15);
	}

	ASSERT_EQ(calls, 2);
}

TEST_F(test_resource_wrapper, moved_wrapper_takes_resource_without_releasing_it)
{
	int calls = 0;
	{
		pointer_wrapper source(new int(5), counting_deleter(calls));
		const pointer_wrapper target(std::move(source));

		ASSERT_EQ(calls, 0);
	}

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, move_of_wrapper_moves_its_exception_callback)
{
	int number = 5;
	int copies = 0;
	storage::resource_wrapper<int*, pointer_deleter, counted_callback> source(&number, leave<int*>, counted_callback(copies));
	const int copies_before_move = copies;

	const auto target = std::move(source);

	ASSERT_EQ(copies, copies_before_move);
}

TEST_F(test_resource_wrapper, move_of_wrapper_may_throw_only_when_move_of_deleter_or_callback_may)
{
	static_assert(std::is_nothrow_move_constructible_v<pointer_wrapper>);
	static_assert(std::is_nothrow_move_constructible_v<reporting_wrapper>);
	static_assert(!std::is_nothrow_move_constructible_v<storage::resource_wrapper<int*, pointer_deleter, callback_with_throwing_move>>);
	static_assert(std::is_nothrow_move_assignable_v<pointer_wrapper>);
	static_assert(std::is_nothrow_move_assignable_v<reporting_wrapper>);
	static_assert(!std::is_nothrow_move_assignable_v<storage::resource_wrapper<int*, deleter_with_throwing_move_assignment>>);
	static_assert(!std::is_nothrow_move_assignable_v<storage::resource_wrapper<int*, pointer_deleter, callback_with_throwing_move>>);
}

TEST_F(test_resource_wrapper, move_assignment_takes_exception_callback_for_next_resource)
{
	int first = 5;
	int second = 7;
	int next = 9;
	int reports_to_source = 0;
	int reports_to_target = 0;
	{
		reporting_wrapper source(&first, fail_to_release, [&reports_to_source](const std::exception&)
			{
				++reports_to_source;
			});
		reporting_wrapper target(&second, fail_to_release, [&reports_to_target](const std::exception&)
			{
				++reports_to_target;
			});

		target = std::move(source);
		target = &next;
	}

	ASSERT_EQ(reports_to_target, 1);
	ASSERT_EQ(reports_to_source, 2);
}

TEST_F(test_resource_wrapper, move_assignment_takes_exception_callback_that_has_no_assignment)
{
	using callback_type = decltype(counting_reports(std::declval<int&>()));
	using wrapper_type = storage::resource_wrapper<int*, pointer_deleter, callback_type>;
	int first = 5;
	int second = 7;
	int next = 9;
	int reports_to_source = 0;
	int reports_to_target = 0;
	{
		wrapper_type source(&first, fail_to_release, counting_reports(reports_to_source));
		wrapper_type target(&second, fail_to_release, counting_reports(reports_to_target));

		target = std::move(source);
		target = &next;
	}

	ASSERT_EQ(reports_to_target, 1);
	ASSERT_EQ(reports_to_source, 2);
}

TEST_F(test_resource_wrapper, move_assignment_takes_deleter_that_has_no_assignment)
{
	numbers released_by_source;
	numbers released_by_target;
	{
		auto source = storage::resource_wrapper(5, recording_release(released_by_source));
		auto target = storage::resource_wrapper(7, recording_release(released_by_target));

		target = std::move(source);
		target = 9;
	}

	ASSERT_EQ(released_by_target, numbers{ 7 });
	ASSERT_EQ(released_by_source, (numbers{ 5, 9 }));
}

TEST_F(test_resource_wrapper, copy_assignment_takes_exception_callback_for_next_resource)
{
	int first = 5;
	int second = 7;
	int next = 9;
	int reports_to_source = 0;
	int reports_to_target = 0;
	{
		const reporting_wrapper source(&first, fail_to_release, [&reports_to_source](const std::exception&)
			{
				++reports_to_source;
			});
		reporting_wrapper target(&second, fail_to_release, [&reports_to_target](const std::exception&)
			{
				++reports_to_target;
			});

		target = source;
		target = &next;
	}

	ASSERT_EQ(reports_to_target, 1);
	ASSERT_EQ(reports_to_source, 2);
}

TEST_F(test_resource_wrapper, move_assignment_releases_previous_resource_and_takes_new_one)
{
	int calls = 0;
	{
		pointer_wrapper target(new int(5), counting_deleter(calls));

		target = pointer_wrapper(new int(10), counting_deleter(calls));

		ASSERT_EQ(calls, 1);
		ASSERT_EQ(*target, 10);
	}

	ASSERT_EQ(calls, 2);
}

TEST_F(test_resource_wrapper, reset_swallows_exception_of_deleter)
{
	int number = 5;
	pointer_wrapper wrapper(&number, fail_to_release);

	ASSERT_NO_THROW(wrapper.reset());
}

TEST_F(test_resource_wrapper, reset_swallows_exception_not_derived_from_std_exception)
{
	int number = 5;
	pointer_wrapper wrapper(&number, [](int*&)
		{
			throw 1;
		});

	ASSERT_NO_THROW(wrapper.reset());
}

TEST_F(test_resource_wrapper, exception_of_deleter_goes_to_callback)
{
	int number = 5;
	std::string reported;
	reporting_wrapper wrapper(&number, fail_to_release, [&reported](const std::exception& failure)
		{
			reported = failure.what();
		});

	wrapper.reset();

	ASSERT_EQ(reported, "release failed");
}

TEST_F(test_resource_wrapper, exception_of_deleter_at_destruction_goes_to_callback_of_wrapper_made_from_lvalue)
{
	int number = 5;
	int* const resource = &number;
	std::string reported;
	{
		const reporting_wrapper wrapper(resource, fail_to_release, [&reported](const std::exception& failure)
			{
				reported = failure.what();
			});
	}

	ASSERT_EQ(reported, "release failed");
}

TEST_F(test_resource_wrapper, exception_of_deleter_is_swallowed_when_wrapper_got_no_callback)
{
	int number = 5;
	reporting_wrapper wrapper(&number, fail_to_release);

	ASSERT_NO_THROW(wrapper.reset());
}

TEST_F(test_resource_wrapper, exception_of_callback_is_swallowed)
{
	int number = 5;
	reporting_wrapper wrapper(&number, fail_to_release, [](const std::exception&)
		{
			throw std::runtime_error("report failed");
		});

	ASSERT_NO_THROW(wrapper.reset());
}

TEST_F(test_resource_wrapper, moved_wrapper_keeps_exception_callback_for_next_resource)
{
	int first = 5;
	int second = 7;
	int reports = 0;
	{
		reporting_wrapper source(&first, fail_to_release, [&reports](const std::exception&)
			{
				++reports;
			});
		reporting_wrapper target(std::move(source));

		target = &second;

		ASSERT_EQ(reports, 1);
	}

	ASSERT_EQ(reports, 2);
}

TEST_F(test_resource_wrapper, reset_without_deleter_throws_deleter_missing_exception)
{
	pointer_wrapper wrapper(nullptr, pointer_deleter{});

	ASSERT_THROW(wrapper.reset(), pointer_wrapper::deleter_missing_exception);
}

TEST_F(test_resource_wrapper, assigning_rvalue_resource_without_deleter_throws_deleter_missing_exception)
{
	int number = 5;
	pointer_wrapper wrapper(nullptr, pointer_deleter{});

	ASSERT_THROW(wrapper = &number, pointer_wrapper::deleter_missing_exception);
}

TEST_F(test_resource_wrapper, assigning_lvalue_resource_without_deleter_throws_deleter_missing_exception)
{
	int number = 5;
	int* const resource = &number;
	pointer_wrapper wrapper(nullptr, pointer_deleter{});

	ASSERT_THROW(wrapper = resource, pointer_wrapper::deleter_missing_exception);
}

TEST_F(test_resource_wrapper, deleter_missing_exception_names_type_of_deleter)
{
	pointer_wrapper wrapper(nullptr, pointer_deleter{});
	std::string message;

	try
	{
		wrapper.reset();
	}
	catch (const pointer_wrapper::deleter_missing_exception& missing)
	{
		message = missing.what();
	}

	ASSERT_NE(message.find(typeid(pointer_deleter).name()), std::string::npos);
}

TEST_F(test_resource_wrapper, deleter_missing_exception_may_throw_while_it_builds_its_text)
{
	static_assert(!std::is_nothrow_constructible_v<pointer_wrapper::deleter_missing_exception, const std::type_info&>);
}

TEST_F(test_resource_wrapper, destruction_without_deleter_reports_only_missing_deleter_to_callback)
{
	int number = 5;
	int missing_deleter_reports = 0;
	int other_reports = 0;
	{
		const reporting_wrapper wrapper(&number, pointer_deleter{}, [&](const std::exception& failure)
			{
				if (dynamic_cast<const reporting_wrapper::deleter_missing_exception*>(&failure) != nullptr)
					++missing_deleter_reports;
				else
					++other_reports;
			});
	}

	ASSERT_EQ(missing_deleter_reports, 1);
	ASSERT_EQ(other_reports, 0);
}

TEST_F(test_resource_wrapper, resource_is_released_when_deleter_cannot_be_copied)
{
	std::vector<int> released;
	int copies_left = 0;

	ASSERT_THROW(static_cast<void>(storage::resource_wrapper<int, limited_copies_deleter>(5, limited_copies_deleter(released, copies_left))), std::runtime_error);
	ASSERT_EQ(released, std::vector<int>{ 5 });
}

TEST_F(test_resource_wrapper, assigned_resource_is_released_when_deleter_cannot_be_copied)
{
	std::vector<int> released;
	int copies_left = 1;
	{
		storage::resource_wrapper<int, limited_copies_deleter> wrapper(5, limited_copies_deleter(released, copies_left));

		ASSERT_THROW(wrapper = 6, std::runtime_error);
		ASSERT_EQ(released, std::vector<int>{ 6 });
	}

	ASSERT_EQ(released, (std::vector<int>{ 6, 5 }));
}

TEST_F(test_resource_wrapper, moved_from_wrapper_is_false)
{
	int calls = 0;
	pointer_wrapper source(new int(5), counting_deleter(calls));

	const pointer_wrapper target(std::move(source));

	ASSERT_FALSE(static_cast<bool>(source));
	ASSERT_FALSE(static_cast<bool>(std::as_const(source)));
	ASSERT_TRUE(static_cast<bool>(target));
}

TEST_F(test_resource_wrapper, text_resource_is_not_compared_with_nullptr)
{
	std::vector<std::string> released;
	{
		const storage::resource_wrapper<std::string_view> view("view", [&released](std::string_view& text)
			{
				released.emplace_back(text);
			});
		const storage::resource_wrapper<std::string> text("text", [&released](std::string& value)
			{
				released.emplace_back(value);
			});
	}

	ASSERT_EQ(released, (std::vector<std::string>{ "text", "view" }));
}

TEST_F(test_resource_wrapper, text_compared_with_characters_is_not_compared_with_nullptr)
{
	int calls = 0;
	{
		const storage::resource_wrapper<comparable_text> wrapper(comparable_text(), [&calls](comparable_text&)
			{
				++calls;
			});
	}

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, deleter_is_not_called_for_null_handle_type)
{
	int calls = 0;
	{
		const storage::resource_wrapper<nullable_handle> wrapper(nullable_handle(nullptr), [&calls](nullable_handle&)
			{
				++calls;
			});
	}

	ASSERT_EQ(calls, 0);
}

TEST_F(test_resource_wrapper, type_built_from_characters_is_not_compared_with_nullptr)
{
	int calls = 0;
	{
		const storage::resource_wrapper<file_name> wrapper(file_name("name"), [&calls](file_name&)
			{
				++calls;
			});
	}

	ASSERT_EQ(calls, 1);
}

TEST_F(test_resource_wrapper, deleter_is_not_called_for_null_smart_pointer_to_characters)
{
	int calls = 0;
	{
		const storage::resource_wrapper<std::shared_ptr<const char>> wrapper(std::shared_ptr<const char>(), [&calls](std::shared_ptr<const char>&)
			{
				++calls;
			});
	}

	ASSERT_EQ(calls, 0);
}

TEST_F(test_resource_wrapper, constant_wrapper_is_range_only_when_constant_resource_is)
{
	static_assert(std::ranges::range<const storage::resource_wrapper<std::vector<int>>>);
	static_assert(!std::ranges::range<const storage::resource_wrapper<mutable_range>>);
}

#if defined(JANECEKVIT_TEST_ASSIGNMENT_NEEDS_MOVE_THAT_CANNOT_THROW)
TEST_F(test_resource_wrapper, assignment_of_callback_moved_only_by_throwing_constructor_is_rejected)
{
	using wrapper_type = storage::resource_wrapper<int*, pointer_deleter, callback_moved_only_by_throwing_constructor>;
	int number = 5;
	wrapper_type source(&number, leave<int*>, callback_moved_only_by_throwing_constructor{});
	wrapper_type target(&number, leave<int*>, callback_moved_only_by_throwing_constructor{});

	target = std::move(source);

	ASSERT_TRUE(static_cast<bool>(target));
}
#endif

TEST_F(test_resource_wrapper, resource_shares_itself_until_last_owner_releases_it)
{
	int calls = 0;
	std::shared_ptr<self_sharing_resource> shared;
	{
		storage::resource_wrapper<self_sharing_resource> wrapper(self_sharing_resource(), [&calls](self_sharing_resource&)
			{
				++calls;
			});
		wrapper.update([&shared](self_sharing_resource& resource)
			{
				shared = resource.shared_from_this();
			});
	}
	const int calls_while_shared = calls;
	shared.reset();

	ASSERT_EQ(calls_while_shared, 0);
	ASSERT_EQ(calls, 1);
}

} // namespace
} // namespace framework_tests
