#include "janecekvit/storage/resource_wrapper.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <list>
#include <stdexcept>
#include <string>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
class test_resource_wrapper : public ::testing::Test
{
};

TEST_F(test_resource_wrapper, TestRelease)
{
	int* released_pointer = nullptr;
	{
		auto wrapper = storage::resource_wrapper<int*>(new int(5), [&](int*& pointer)
			{
				if (released_pointer == pointer)
					released_pointer = nullptr;

				delete pointer;
				pointer = nullptr;
			});

		released_pointer = wrapper;
		ASSERT_NE(nullptr, released_pointer);
		ASSERT_EQ(*wrapper, 5);
	}

	ASSERT_EQ(nullptr, released_pointer);
}

TEST_F(test_resource_wrapper, TestUserConversion)
{
	auto wrapper = storage::resource_wrapper<int*>(new int(5), [](int*& pointer)
		{
			delete pointer;
			pointer = nullptr;
		});

	int& reference = *wrapper;
	int* converted_pointer = wrapper;
	bool converted_bool = wrapper;

	ASSERT_NE(nullptr, converted_pointer);

	ASSERT_EQ(*converted_pointer, 5);
	ASSERT_EQ(*wrapper, 5);
	ASSERT_EQ(reference, 5);
	ASSERT_TRUE(converted_bool);
}

TEST_F(test_resource_wrapper, TestDeductionLValue)
{
	int* pointer = new int(42);
	auto wrapper = storage::resource_wrapper(pointer, [](int*& resource)
		{
			delete resource;
			resource = nullptr;
		});

	ASSERT_EQ(*wrapper, 42);
}

TEST_F(test_resource_wrapper, TestDeductionConstLvalue)
{
	const int value = 100;
	auto wrapper = storage::resource_wrapper(value, [](int& resource)
		{
			resource = 0;
		});

	ASSERT_EQ(static_cast<int>(wrapper), 100);
}

TEST_F(test_resource_wrapper, DeductionAcceptsCapturingDeleter)
{
	int released = 0;
	{
		auto wrapper = storage::resource_wrapper(new int(5), [&released](int*& pointer)
			{
				delete pointer;
				pointer = nullptr;
				++released;
			});

		ASSERT_EQ(*wrapper, 5);
	}

	ASSERT_EQ(released, 1);
}

TEST_F(test_resource_wrapper, TestReset)
{
	int* released_pointer = nullptr;
	{
		auto wrapper = storage::resource_wrapper<int*>(new int(5), [&](int*& pointer)
			{
				if (released_pointer == pointer)
					released_pointer = nullptr;

				delete pointer;
				pointer = nullptr;
			});

		released_pointer = wrapper;
		ASSERT_NE(nullptr, released_pointer);

		wrapper.reset();

		ASSERT_EQ(nullptr, released_pointer);
	}

	ASSERT_EQ(nullptr, released_pointer);
}

TEST_F(test_resource_wrapper, DeleterIsNotCalledForNullResource)
{
	int deleter_calls = 0;
	{
		auto wrapper = storage::resource_wrapper<int*>(nullptr, [&deleter_calls](int*&)
			{
				++deleter_calls;
			});
	}

	ASSERT_EQ(deleter_calls, 0);
}

TEST_F(test_resource_wrapper, ResetRunsDeleterOnlyForHeldResource)
{
	int deleter_calls = 0;
	{
		auto wrapper = storage::resource_wrapper<int*>(new int(5), [&deleter_calls](int*& pointer)
			{
				delete pointer;
				pointer = nullptr;
				++deleter_calls;
			});

		wrapper.reset();
	}

	ASSERT_EQ(deleter_calls, 1);
}

TEST_F(test_resource_wrapper, ResourceFilledAfterResetIsReleased)
{
	int deleter_calls = 0;
	{
		auto wrapper = storage::resource_wrapper<int*>(new int(5), [&deleter_calls](int*& pointer)
			{
				delete pointer;
				pointer = nullptr;
				++deleter_calls;
			});

		wrapper.reset();
		wrapper.update([](int*& pointer)
			{
				pointer = new int(7);
			});
	}

	ASSERT_EQ(deleter_calls, 2);
}

TEST_F(test_resource_wrapper, TestRetrieve)
{
	auto wrapper = storage::resource_wrapper<std::list<int>>(std::list<int>{ 1, 2 }, [](std::list<int>& list)
		{
			list.clear();
		});

	ASSERT_EQ(size_t{ 2 }, wrapper->size());

	bool retrieve_called = false;
	wrapper.retrieve([&](auto&&)
		{
			ASSERT_EQ(size_t{ 2 }, wrapper->size());
			retrieve_called = true;
		});

	ASSERT_TRUE(retrieve_called);
}

TEST_F(test_resource_wrapper, TestUpdate)
{
	auto wrapper = storage::resource_wrapper<std::list<int>>(std::list<int>{ 1, 2 }, [](std::list<int>& list)
		{
			list.clear();
		});

	ASSERT_EQ(size_t{ 2 }, wrapper->size());

	wrapper.update([](auto&& list)
		{
			list.emplace_back(3);
		});

	ASSERT_EQ(size_t{ 3 }, wrapper->size());
}

TEST_F(test_resource_wrapper, TestContainers)
{
	auto list = std::list<int>{ 10, 20, 30 };
	auto wrapper = storage::resource_wrapper<std::list<int>>(std::move(list), [](std::list<int>& resource)
		{
			resource.clear();
		});

	ASSERT_EQ(size_t{ 3 }, wrapper->size());

	auto first = wrapper.begin();
	auto last = --wrapper.end();

	ASSERT_EQ(10, *first);
	ASSERT_EQ(30, *last);

	ASSERT_EQ(size_t{ 3 }, wrapper->size());
}

TEST_F(test_resource_wrapper, TestReassignment)
{
	int deleter_calls = 0;
	{
		auto wrapper = storage::resource_wrapper<int*>(new int(5), [&deleter_calls](int*& pointer)
			{
				delete pointer;
				pointer = nullptr;
				deleter_calls++;
			});

		ASSERT_EQ(5, *wrapper);

		wrapper = new int(10);
		ASSERT_EQ(10, *wrapper);
		ASSERT_EQ(1, deleter_calls);
	}

	ASSERT_EQ(2, deleter_calls);
}

TEST_F(test_resource_wrapper, TestMoveReassignmentWithCopyDestruction)
{
	int deleter_calls = 0;
	auto deleter = [&deleter_calls](int*& pointer)
	{
		delete pointer;
		pointer = nullptr;
		deleter_calls++;
	};

	{
		auto first_wrapper = storage::resource_wrapper<int*>(new int(5), deleter);

		int* result = first_wrapper;
		ASSERT_EQ(*result, 5);
		ASSERT_EQ(*first_wrapper, 5);
		ASSERT_EQ(deleter_calls, 0);

		first_wrapper = storage::resource_wrapper<int*>(new int(10), deleter);

		ASSERT_EQ(*first_wrapper, 10);
		ASSERT_EQ(deleter_calls, 1);

		auto second_wrapper = storage::resource_wrapper<int*>(new int(15), deleter);

		first_wrapper = second_wrapper;
		ASSERT_EQ(*first_wrapper, 15);
		ASSERT_EQ(deleter_calls, 2);
	}
	ASSERT_EQ(deleter_calls, 3);
}

TEST_F(test_resource_wrapper, TestDeleterException)
{
	auto wrapper = storage::resource_wrapper(new int(5), [](int*& pointer)
		{
			delete pointer;
			pointer = nullptr;
			throw std::runtime_error("Deleter exception");
		});

	ASSERT_EQ(*wrapper, 5);
	ASSERT_NO_THROW(wrapper.reset());
}

TEST_F(test_resource_wrapper, TestDeleterExceptionCallback)
{
	std::string received_message;
	auto wrapper = storage::resource_wrapper(
		new int(5), [](int*& pointer)
		{
			delete pointer;
			pointer = nullptr;
			throw std::runtime_error("Deleter exception");
		},
		[&received_message](const std::exception& ex)
		{
			received_message = ex.what();
		});

	ASSERT_EQ(*wrapper, 5);
	ASSERT_EQ(""s, received_message);
	wrapper.reset();
	ASSERT_EQ("Deleter exception"s, received_message);
}

TEST_F(test_resource_wrapper, TestDeleterExceptionCallbackLvalue)
{
	int* pointer = new int(50);
	bool exception_handled = false;

	{
		auto wrapper = storage::resource_wrapper(
			pointer,
			[](int*& resource)
			{
				delete resource;
				resource = nullptr;
				throw std::runtime_error("Test exception");
			},
			[&exception_handled](const std::exception&)
			{
				exception_handled = true;
			});

		ASSERT_EQ(*wrapper, 50);
		wrapper.reset();
	}

	ASSERT_TRUE(exception_handled);
}

TEST_F(test_resource_wrapper, TestMoveKeepsExceptionCallback)
{
	int callback_calls = 0;
	{
		auto source = storage::resource_wrapper<int*, std::function<void(int*&)>, std::function<void(const std::exception&)>>(
			new int(5),
			[](int*& pointer)
			{
				delete pointer;
				pointer = nullptr;
				throw std::runtime_error("Deleter exception");
			},
			[&callback_calls](const std::exception&)
			{
				callback_calls++;
			});

		auto target = std::move(source);
		target.reset();
		ASSERT_EQ(1, callback_calls);
	}

	ASSERT_EQ(1, callback_calls);
}

TEST_F(test_resource_wrapper, TestDeleterNonStdException)
{
	auto wrapper = storage::resource_wrapper<int*>(new int(5), [](int*& pointer)
		{
			delete pointer;
			pointer = nullptr;
			throw 1;
		});

	wrapper.reset();
	int* value = wrapper;
	ASSERT_EQ(nullptr, value);
}

TEST_F(test_resource_wrapper, TestSimpleStruct)
{
	struct simple_struct
	{
		int* value = nullptr;
	};

	int* released_value = new int(5);
	simple_struct resource = { released_value };

	{
		auto wrapper = storage::resource_wrapper<simple_struct>(resource, [&released_value](simple_struct& wrapped)
			{
				if (released_value == wrapped.value)
					released_value = nullptr;
				delete wrapped.value;
				wrapped.value = nullptr;
			});
		ASSERT_NE(nullptr, released_value);
		ASSERT_EQ(*(wrapper->value), 5);
	}

	ASSERT_EQ(nullptr, released_value);
}

TEST_F(test_resource_wrapper, TestNonCopyableResource)
{
	struct non_copyable
	{
		int value = 0;

		explicit non_copyable(int initial)
			: value(initial)
		{
		}

		non_copyable(const non_copyable&) = delete;
		non_copyable(non_copyable&&) = default;
		non_copyable& operator=(const non_copyable&) = delete;
		non_copyable& operator=(non_copyable&&) = default;
		~non_copyable() = default;
	};

	bool deleter_called = false;
	{
		auto wrapper = storage::resource_wrapper<non_copyable>(
			non_copyable{ 77 },
			[&deleter_called](non_copyable& resource)
			{
				deleter_called = true;
				resource.value = 0;
			});

		ASSERT_EQ(wrapper->value, 77);
	}
	ASSERT_TRUE(deleter_called);
}

TEST_F(test_resource_wrapper, TestPerfectForwardingPreservation)
{
	struct copy_move_counter
	{
		int* copy_count = nullptr;
		int* move_count = nullptr;

		copy_move_counter(int* copy_counter, int* move_counter)
			: copy_count(copy_counter)
			, move_count(move_counter)
		{
		}

		copy_move_counter(const copy_move_counter& other)
			: copy_count(other.copy_count)
			, move_count(other.move_count)
		{
			(*copy_count)++;
		}

		copy_move_counter(copy_move_counter&& other) noexcept
			: copy_count(other.copy_count)
			, move_count(other.move_count)
		{
			(*move_count)++;
		}

		copy_move_counter& operator=(const copy_move_counter&) = delete;
		copy_move_counter& operator=(copy_move_counter&&) = delete;
		~copy_move_counter() = default;
	};

	int copies = 0;
	int moves = 0;

	{
		auto moved_wrapper = storage::resource_wrapper<copy_move_counter>(
			copy_move_counter{ &copies, &moves },
			[](copy_move_counter&)
			{
			});

		ASSERT_EQ(copies, 0);
		ASSERT_GE(moves, 1);
	}

	copies = 0;
	moves = 0;

	{
		copy_move_counter source{ &copies, &moves };
		auto copied_wrapper = storage::resource_wrapper<copy_move_counter>(
			source,
			[](copy_move_counter&)
			{
			});

		ASSERT_GE(copies, 1);
	}
}

TEST_F(test_resource_wrapper, TestFileHandle)
{
	const char* file_name = "test_wrapper_file.txt";
	bool file_was_closed = false;

	{
		auto wrapper = storage::resource_wrapper<std::ofstream>(
			std::ofstream(file_name),
			[&file_was_closed](std::ofstream& file)
			{
				if (file.is_open())
				{
					file.close();
					file_was_closed = true;
				}
			});

		ASSERT_TRUE(wrapper->is_open());
		wrapper->write("Test data\n", 10);
	}

	ASSERT_TRUE(file_was_closed);
	std::remove(file_name);
}

} // namespace framework_tests
