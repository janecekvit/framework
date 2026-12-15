#include "janecekvit/storage/heterogeneous_container.h"

#include <algorithm>
#include <any>
#include <functional>
#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <memory>
#include <ranges>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
namespace
{
#ifndef NDEBUG
constexpr size_t iterations = 1'000'000;
#else
constexpr size_t iterations = 100'000'000;
#endif

template <class _Container, class _Value>
concept emplaceable = requires(_Container container, _Value value) { container.emplace(std::forward<_Value>(value)); };

struct unknown_type_test
{
	int number = 0;

	unknown_type_test(int value)
		: number(value)
	{
	}

	constexpr int operator()()
	{
		return number;
	}

	constexpr operator int() const
	{
		return number;
	}

	constexpr operator int&()
	{
		return number;
	}
};

std::list<int> to_list(const std::list<std::reference_wrapper<unknown_type_test>>& values)
{
	std::list<int> result;
	for (const auto& value : values)
		result.emplace_back(static_cast<int>(value.get()));
	return result;
}

std::list<int> to_list(const std::list<std::reference_wrapper<const unknown_type_test>>& values)
{
	std::list<int> result;
	for (const auto& value : values)
		result.emplace_back(static_cast<int>(value.get()));
	return result;
}

template <typename _T>
std::list<_T> to_list(const std::list<std::reference_wrapper<const _T>>& values)
{
	std::list<_T> result;
	for (const auto& value : values)
		result.emplace_back(value);
	return result;
}

std::list<std::string> to_list(const std::list<std::reference_wrapper<const char*>>& values)
{
	std::list<std::string> result;
	for (const auto& value : values)
		result.emplace_back(value);
	return result;
}

template <typename _T>
std::list<_T> to_list(const std::list<std::reference_wrapper<_T>>& values)
{
	std::list<_T> result;
	for (const auto& value : values)
		result.emplace_back(value);
	return result;
}

storage::heterogeneous_container<> make_container()
{
	std::function<void(int&)> add_ten = [](int& value)
	{
		value += 10;
	};

	std::function<void(int&)> add_twenty = [](int& value)
	{
		value += 20;
	};

	std::function<std::string(std::string&&)> append_123 = [](std::string&& text)
	{
		text += "123";
		return text;
	};

	std::function<std::string(std::string&&)> append_456 = [](std::string&& text)
	{
		text += "456";
		return text;
	};

	return storage::heterogeneous_container(25, 331, 1.1, "string"s, "kase"s, std::make_tuple(25.1, 333.1), add_ten, add_twenty, append_123, append_456, unknown_type_test(5), unknown_type_test(10));
}
} // namespace

class test_heterogeneous_container : public ::testing::Test
{
};

TEST_F(test_heterogeneous_container, TestConstruction)
{
	storage::heterogeneous_container container(10, 20, 30, 40, "ANO"s, "NE"s, "NEVIM"s, std::make_tuple(50, 60, 70, 80, 90), std::initializer_list<int>{ 100, 110 });
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110 }));
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "ANO", "NE", "NEVIM" }));
}

TEST_F(test_heterogeneous_container, TestEmplace)
{
	storage::heterogeneous_container container;
	container.emplace(10, 20, 30, 40, "ANO"s, "NE"s, "NEVIM"s, std::make_tuple(50, 60, 70, 80, 90), std::initializer_list<int>{ 100, 110 });
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110 }));
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "ANO", "NE", "NEVIM" }));
}

TEST_F(test_heterogeneous_container, TestClear)
{
	auto container = make_container();
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "string", "kase" }));

	container.clear<int>();
	ASSERT_THROW(
		{
			std::ignore = container.first<int>();
		},
		storage::heterogeneous_container<>::bad_access);
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "string", "kase" }));

	container.clear();
	ASSERT_THROW(
		{
			std::ignore = container.first<int>();
		},
		storage::heterogeneous_container<>::bad_access);
	ASSERT_THROW(
		{
			std::ignore = container.first<std::string>();
		},
		storage::heterogeneous_container<>::bad_access);
}

TEST_F(test_heterogeneous_container, TestSize)
{
	auto container = make_container();
	ASSERT_EQ(size_t{ 2 }, container.size<int>());
	ASSERT_EQ(size_t{ 3 }, container.size<double>());
	ASSERT_EQ(size_t{ 2 }, container.size<std::string>());
	ASSERT_EQ(size_t{ 0 }, container.size<float>());

	ASSERT_EQ(size_t{ 13 }, container.size());
}

TEST_F(test_heterogeneous_container, TestEmpty)
{
	auto container = make_container();
	ASSERT_FALSE(container.empty<int>());
	ASSERT_FALSE(container.empty<double>());
	ASSERT_FALSE(container.empty<std::string>());
	ASSERT_TRUE(container.empty<float>());

	ASSERT_FALSE(container.empty());
}

TEST_F(test_heterogeneous_container, TestContains)
{
	auto container = make_container();
	ASSERT_TRUE(container.contains<int>());
	ASSERT_TRUE(container.contains<double>());
	ASSERT_TRUE(container.contains<std::string>());
	ASSERT_FALSE(container.contains<float>());
}

TEST_F(test_heterogeneous_container, TestFirst)
{
	auto container = make_container();
	container.first<int>() = 40;
	container.first<std::string>() = "XXX";
	container.first<unknown_type_test>() = 100;

	ASSERT_EQ(container.first<int>(), 40);
	ASSERT_EQ(container.first<std::string>(), "XXX"s);
	ASSERT_EQ(static_cast<int>(container.first<unknown_type_test>()), 100);

	ASSERT_THROW(
		{
			std::ignore = container.first<float>();
		},
		storage::heterogeneous_container<>::bad_access);
}

TEST_F(test_heterogeneous_container, TestFirstConst)
{
	const auto container = make_container();
	ASSERT_EQ(container.first<int>(), 25);
	ASSERT_EQ(container.first<std::string>(), "string"s);
	ASSERT_EQ(static_cast<int>(container.first<unknown_type_test>()), 5);

	ASSERT_THROW(
		{
			std::ignore = container.first<float>();
		},
		storage::heterogeneous_container<>::bad_access);
}

TEST_F(test_heterogeneous_container, TestGet)
{
	auto container = make_container();
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "string", "kase" }));
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 5, 10 }));

	container.get<int>(0) = 100;
	container.get<int>(1) = 200;
	container.get<unknown_type_test>(1) = 500;

	ASSERT_EQ(container.get<int>(0), 100);
	ASSERT_EQ(container.get<int>(1), 200);
	ASSERT_EQ(static_cast<int>(container.get<unknown_type_test>(1)), 500);

	auto&& values = container.get<int>();
	values.begin()->get() = 1000;
	std::next(values.begin())->get() = 2000;
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 1000, 2000 }));

	auto&& unknown_values = container.get<unknown_type_test>();
	unknown_values.begin()->get() = 1000;
	std::next(unknown_values.begin())->get() = 2000;
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 1000, 2000 }));
}

TEST_F(test_heterogeneous_container, TestGetConst)
{
	const auto container = make_container();
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(to_list(container.get<std::string>()), (std::list<std::string>{ "string", "kase" }));
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 5, 10 }));

	ASSERT_EQ(container.get<int>(0), 25);
	ASSERT_EQ(container.get<int>(1), 331);
	ASSERT_EQ(static_cast<int>(container.get<unknown_type_test>(1)), 10);

	ASSERT_THROW(
		{
			std::ignore = container.get<int>(2);
		},
		storage::heterogeneous_container<>::bad_access);

	ASSERT_EQ(container.get<std::string>(0), "string"s);
	ASSERT_EQ(container.get<std::string>(1), "kase"s);
}

TEST_F(test_heterogeneous_container, TestVisit)
{
	auto container = make_container();
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 5, 10 }));

	container.visit<int>([&](int& value)
		{
			value += 100;
		});
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 125, 431 }));

	container.visit<unknown_type_test>([&](unknown_type_test& value)
		{
			value += 100;
		});
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 105, 110 }));
}

TEST_F(test_heterogeneous_container, TestVisitConst)
{
	const auto container = make_container();
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(to_list(container.get<unknown_type_test>()), (std::list<int>{ 5, 10 }));

	std::list<int> results;
	container.visit<int>([&](const int& value)
		{
			results.emplace_back(value);
		});
	ASSERT_EQ(results, (std::list<int>{ 25, 331 }));

	std::list<int> unknown_results;
	container.visit<unknown_type_test>([&](const unknown_type_test& value)
		{
			unknown_results.emplace_back(value);
		});
	ASSERT_EQ(unknown_results, (std::list<int>{ 5, 10 }));
}

TEST_F(test_heterogeneous_container, TestCallMethods)
{
	auto container = make_container();

	int result = 5;
	container.call_first<std::function<void(int&)>>(result);
	ASSERT_EQ(15, result);

	container.call<std::function<void(int&)>>(1, result);
	ASSERT_EQ(35, result);

	std::string text_result = container.call_first<std::function<std::string(std::string&&)>>("Test ");
	ASSERT_EQ("Test 123"s, text_result);

	text_result = container.call<std::function<std::string(std::string&&)>>(1, "Test ");
	ASSERT_EQ("Test 456"s, text_result);

	ASSERT_THROW(
		{
			container.call_first<std::function<void(std::string&&)>>("Test ");
		},
		storage::heterogeneous_container<>::bad_access);

	result = 0;
	container.call_all<std::function<void(int&)>>(result);
	ASSERT_EQ(30, result);

	auto results = container.call_all<std::function<std::string(std::string&&)>>("Test ");
	ASSERT_EQ(results, (std::list<std::string>{ "Test 123", "Test 456" }));

	ASSERT_EQ(container.size<std::function<void(int&)>>(), size_t{ 2 });
	ASSERT_TRUE(container.contains<std::function<void(int&)>>());

	ASSERT_EQ(container.size<std::function<std::string(std::string&&)>>(), size_t{ 2 });
	ASSERT_TRUE(container.contains<std::function<std::string(std::string&&)>>());

	container.clear<std::function<void(int&)>>();

	ASSERT_EQ(container.size<std::function<void(int&)>>(), size_t{ 0 });
	ASSERT_FALSE(container.contains<std::function<void(int&)>>());

	ASSERT_EQ(container.size<std::function<std::string(std::string&&)>>(), size_t{ 2 });
	ASSERT_TRUE(container.contains<std::function<std::string(std::string&&)>>());

	container.clear();

	ASSERT_EQ(container.size<std::function<void(int&)>>(), size_t{ 0 });
	ASSERT_FALSE(container.contains<std::function<void(int&)>>());

	ASSERT_EQ(container.size<std::function<std::string(std::string&&)>>(), size_t{ 0 });
	ASSERT_FALSE(container.contains<std::function<std::string(std::string&&)>>());
}

TEST_F(test_heterogeneous_container, TestContainerInClass)
{
	class container_owner
	{
	public:
		container_owner()
		{
			std::function<void(int&)> add_ten = [](int& value)
			{
				value += 10;
			};

			_container = std::make_unique<storage::heterogeneous_container<>>(add_ten);
		}

		int call()
		{
			int result = 0;
			_container->call_first<std::function<void(int&)>>(result);
			return result;
		}

	private:
		std::unique_ptr<storage::heterogeneous_container<>> _container = nullptr;
	};

	container_owner owner;
	ASSERT_EQ(10, owner.call());
}

TEST_F(test_heterogeneous_container, TestTupleUnpack)
{
	auto container = storage::heterogeneous_container(std::make_tuple(1, 2, 3, "1", "10"));

	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 1, 2, 3 }));
	ASSERT_EQ(to_list(container.get<const char*>()), (std::list<std::string>{ "1", "10" }));
}

TEST_F(test_heterogeneous_container, TestInitializerListUnpack)
{
	auto container = storage::heterogeneous_container(std::initializer_list<int>{ 1, 2, 3 });
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 1, 2, 3 }));
}

TEST_F(test_heterogeneous_container, TestUserDefinedTypes)
{
	static_assert(storage::heterogeneous_container<>::is_known_type<int>, "T must be integral type.");
	static_assert(!storage::heterogeneous_container<>::is_known_type<std::shared_ptr<int>>, "T must be shared_ptr type.");

	static_assert(storage::heterogeneous_container<std::shared_ptr<int>, std::shared_ptr<char>>::is_known_type<int>, "T must be integral type.");
	static_assert(storage::heterogeneous_container<std::shared_ptr<int>, std::shared_ptr<char>>::is_known_type<std::shared_ptr<int>>, "T must be shared_ptr type.");
	auto container = storage::heterogeneous_container<std::shared_ptr<int>, std::shared_ptr<char>>(std::make_tuple(1, 2, 3, "1", "10"), std::make_shared<int>(5));
	ASSERT_EQ(*container.first<std::shared_ptr<int>>(), 5);
}

TEST_F(test_heterogeneous_container, TestIterators)
{
	int count = 0;
	int int_count = 0;
	auto container = make_container();
	for (auto&& item : container)
	{
		if (item.is_type<int>())
		{
			item.get<int>() += 100;
			int_count++;
		}

		count++;
	}

	ASSERT_EQ(count, 13);
	ASSERT_EQ(int_count, 2);
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 125, 431 }));
}

TEST_F(test_heterogeneous_container, TestIteratorsConst)
{
	int count = 0;
	int int_count = 0;
	int unknown_type_count = 0;
	const auto container = make_container();
	for (auto&& item : container)
	{
		if (item.is_type<int>())
			int_count++;

		if (item.is_type<unknown_type_test>())
			unknown_type_count++;

		count++;
	}

	ASSERT_EQ(count, 13);
	ASSERT_EQ(int_count, 2);
	ASSERT_EQ(unknown_type_count, 2);
}

TEST_F(test_heterogeneous_container, PerformanceVariant)
{
	std::variant<int, std::string> number = 5;
	std::variant<int, std::string> text = std::string("ANO");

	for (size_t i = 0; i < iterations; i++)
	{
		[[maybe_unused]] int& number_result = std::get<int>(number);
		[[maybe_unused]] std::string& text_result = std::get<std::string>(text);
	}
}

TEST_F(test_heterogeneous_container, PerformanceAnyCast)
{
	std::any number = 5;
	std::any text = std::string("ANO");
	for (size_t i = 0; i < iterations; i++)
	{
		[[maybe_unused]] auto number_result = std::any_cast<int&>(number);
		[[maybe_unused]] auto text_result = std::any_cast<std::string&>(text);
	}
}

TEST_F(test_heterogeneous_container, PerformanceHeterogenousContainer)
{
	storage::heterogeneous_container container(5, std::string("ANO"));
	auto numbers = container.get<int>();
	auto texts = container.get<std::string>();
	auto& number = numbers.front().get();
	auto& text = texts.front().get();

	for (size_t i = 0; i < iterations; i++)
	{
		[[maybe_unused]] auto& number_result = number;
		[[maybe_unused]] auto& text_result = text;
	}
}

TEST_F(test_heterogeneous_container, TestEmptyContainerEdgeCases)
{
	storage::heterogeneous_container<> container;
	ASSERT_TRUE(container.empty());
	ASSERT_EQ(container.size(), 0);
	ASSERT_EQ(container.begin(), container.end());
}

TEST_F(test_heterogeneous_container, TestContainerEdgeCases)
{
	storage::heterogeneous_container<> container;
	ASSERT_THROW(std::ignore = container.first<int>(), storage::heterogeneous_container<>::bad_access);
	ASSERT_THROW(std::ignore = container.get<int>(0), storage::heterogeneous_container<>::bad_access);
	ASSERT_FALSE(container.contains<int>());
}

TEST_F(test_heterogeneous_container, TestMoveSemantics)
{
	auto source = make_container();
	ASSERT_EQ(source.size<int>(), 2);

	auto moved = std::move(source);
	ASSERT_EQ(moved.size<int>(), 2);
	ASSERT_EQ(to_list(moved.get<int>()), (std::list<int>{ 25, 331 }));
	ASSERT_EQ(source.size<int>(), 0);

	storage::heterogeneous_container<> assigned;
	assigned = std::move(moved);
	ASSERT_EQ(assigned.size<int>(), 2);
	ASSERT_EQ(moved.size<int>(), 0);
}

TEST_F(test_heterogeneous_container, TestConstIterators)
{
	const auto container = make_container();

	int count = 0;
	for (const auto& item : container)
	{
		if (item.is_type<int>())
		{
			[[maybe_unused]] const auto& value = item.get<int>();
		}
		count++;
	}

	ASSERT_EQ(count, 13);
	ASSERT_EQ(to_list(container.get<int>()), (std::list<int>{ 25, 331 }));
}

TEST_F(test_heterogeneous_container, TestIteratorIncrementEdgeCases)
{
	storage::heterogeneous_container<> container(1, 2, 3);

	auto position = container.begin();
	int count = 0;
	while (position != container.end())
	{
		++position;
		count++;
	}
	ASSERT_EQ(count, 3);
}

TEST_F(test_heterogeneous_container, TestLargeDatasetPerformance)
{
	storage::heterogeneous_container<> container;

	for (int i = 0; i < 10000; ++i)
	{
		container.emplace(i, std::string("str") + std::to_string(i), static_cast<double>(i) * 1.5);
	}

	ASSERT_EQ(container.size<int>(), 10000);
	ASSERT_EQ(container.size<std::string>(), 10000);
	ASSERT_EQ(container.size<double>(), 10000);

	int count = 0;
	for ([[maybe_unused]] const auto& item : container)
	{
		count++;
	}
	ASSERT_EQ(count, 30000);
}

TEST_F(test_heterogeneous_container, TestTypeKeyStability)
{
	storage::heterogeneous_container<> first_container;
	storage::heterogeneous_container<> second_container;

	first_container.emplace(42);
	second_container.emplace(99);

	ASSERT_TRUE(first_container.contains<int>());
	ASSERT_TRUE(second_container.contains<int>());
	ASSERT_EQ(first_container.first<int>(), 42);
	ASSERT_EQ(second_container.first<int>(), 99);
}

TEST_F(test_heterogeneous_container, TestTypeReserve)
{
	storage::heterogeneous_container<> container;

	container.reserve<int>(5);
	container.emplace(42);
	ASSERT_TRUE(container.contains<int>());
	ASSERT_EQ(container.first<int>(), 42);
}

TEST_F(test_heterogeneous_container, TestCopyFromNonConstLvalue)
{
	storage::heterogeneous_container<> source(1, 2, 3);
	storage::heterogeneous_container<> copy(source);

	ASSERT_EQ(size_t{ 3 }, copy.size());
	ASSERT_FALSE(copy.contains<storage::heterogeneous_container<>>());
}

TEST_F(test_heterogeneous_container, TestIterateWithEmptyTypeStorage)
{
	storage::heterogeneous_container<> container;
	container.reserve<int>(5);

	int count = 0;
	for ([[maybe_unused]] const auto& item : container)
		count++;

	ASSERT_EQ(count, 0);
	ASSERT_EQ(container.begin(), container.end());
}

TEST_F(test_heterogeneous_container, TestCallAllDoesNotMoveArguments)
{
	storage::heterogeneous_container<> container;
	std::vector<std::string> received;
	container.emplace(std::function<void(std::string)>([&received](std::string value)
		{
			received.emplace_back(std::move(value));
		}));
	container.emplace(std::function<void(std::string)>([&received](std::string value)
		{
			received.emplace_back(std::move(value));
		}));

	container.call_all<std::function<void(std::string)>>(std::string("long enough to skip small string optimization"));

	ASSERT_EQ(size_t{ 2 }, received.size());
	ASSERT_EQ(received[0], received[1]);
}

TEST_F(test_heterogeneous_container, TestCopyAssignment)
{
	const storage::heterogeneous_container<> source(1, 2);
	storage::heterogeneous_container<> target;
	target = source;

	ASSERT_EQ(size_t{ 2 }, target.size());
}

TEST_F(test_heterogeneous_container, TestSizeTypeAndDuplicateUserType)
{
	storage::heterogeneous_container<int> container;
	container.emplace(size_t{ 5 });
	container.emplace(6);

	ASSERT_EQ(size_t{ 5 }, container.first<size_t>());
	ASSERT_EQ(6, container.first<int>());
}

TEST_F(test_heterogeneous_container, TestCallAllForwardsRvalueToEveryCallback)
{
	storage::heterogeneous_container<> container;
	std::vector<std::string> received;
	for (int i = 0; i < 2; i++)
	{
		container.emplace(std::function<void(std::string&&)>([&received](std::string&& value)
			{
				received.emplace_back(std::move(value));
			}));
	}

	container.call_all<std::function<void(std::string&&)>>(std::string("long enough to skip small string optimization"));

	ASSERT_EQ(size_t{ 2 }, received.size());
	ASSERT_EQ(received[0], received[1]);
}

TEST_F(test_heterogeneous_container, MutableArrayIsRejected)
{
	using container_type = storage::heterogeneous_container<>;
	using character_buffer = char[16];
	using wide_buffer = wchar_t[16];
	using number_buffer = int[4];

	const bool constructs_from_buffer = std::is_constructible_v<container_type, character_buffer&>;
	const bool constructs_from_later_buffer = std::is_constructible_v<container_type, int, wide_buffer&>;
	const bool item_constructs_from_buffer = std::is_constructible_v<container_type::item, character_buffer&>;
	const bool emplaces_buffer = emplaceable<container_type, number_buffer&>;

	ASSERT_FALSE(constructs_from_buffer);
	ASSERT_FALSE(constructs_from_later_buffer);
	ASSERT_FALSE(item_constructs_from_buffer);
	ASSERT_FALSE(emplaces_buffer);
}

TEST_F(test_heterogeneous_container, ConstArrayAndPointerAreAccepted)
{
	using container_type = storage::heterogeneous_container<>;
	using literal = const char[5];

	const bool constructs_from_literal = std::is_constructible_v<container_type, literal&>;
	const bool constructs_from_pointer = std::is_constructible_v<container_type, char*>;
	const bool emplaces_literal = emplaceable<container_type, literal&>;

	ASSERT_TRUE(constructs_from_literal);
	ASSERT_TRUE(constructs_from_pointer);
	ASSERT_TRUE(emplaces_literal);
}

TEST_F(test_heterogeneous_container, IteratorIsForwardIterator)
{
	using container_type = storage::heterogeneous_container<>;
	const bool iterates_forward = std::forward_iterator<container_type::iterator>;
	const bool iterates_forward_over_const = std::forward_iterator<container_type::const_iterator>;
	const bool is_range = std::ranges::forward_range<container_type>;
	const bool is_const_range = std::ranges::forward_range<const container_type>;

	ASSERT_TRUE(iterates_forward);
	ASSERT_TRUE(iterates_forward_over_const);
	ASSERT_TRUE(is_range);
	ASSERT_TRUE(is_const_range);
}

TEST_F(test_heterogeneous_container, RangeAlgorithmVisitsEveryItem)
{
	using item_type = storage::heterogeneous_container<>::item;
	const storage::heterogeneous_container<> container(1, 2, "text"s);

	const auto numbers = std::ranges::count_if(container, [](const item_type& element)
		{
			return element.is_type<int>();
		});

	ASSERT_EQ(std::ranges::distance(container), 3);
	ASSERT_EQ(numbers, 2);
}

TEST_F(test_heterogeneous_container, SingleValueDoesNotConvertToContainer)
{
	using container_type = storage::heterogeneous_container<>;
	const bool converts = std::is_convertible_v<int, container_type>;
	const bool constructs = std::is_constructible_v<container_type, int>;
	const container_type listed = { 1, 2.5 };

	ASSERT_FALSE(converts);
	ASSERT_TRUE(constructs);
	ASSERT_EQ(listed.size(), size_t{ 2 });
}

TEST_F(test_heterogeneous_container, ClearOfMissingTypeDoesNothing)
{
	storage::heterogeneous_container<> container(1);

	ASSERT_NO_THROW(container.clear<std::string>());
	ASSERT_EQ(container.size(), size_t{ 1 });
}
} // namespace framework_tests
