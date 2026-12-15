#define __legacy
#include "janecekvit/storage/parameter_pack.h"

#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <type_traits>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
namespace
{
class interface
{
public:
	virtual ~interface() = default;
	virtual int do_something() = 0;
};

class derived : public virtual interface
{
public:
	int do_something() final
	{
		return 1111;
	}
};
} // namespace

class test_parameter_pack : public ::testing::Test
{
};

TEST_F(test_parameter_pack, TestParameterPackCxx17)
{
	int raw_value = 666;
	auto shared_value = std::make_shared<int>(777);
	derived derived_object;

	auto&& pack = storage::parameter_pack(25, 333, &raw_value, shared_value, &derived_object);
	auto&& [first_number, second_number, number_pointer, shared_number, derived_pointer] = pack.get_pack<int, int, int*, std::shared_ptr<int>, derived*>();

	ASSERT_EQ(first_number, 25);
	ASSERT_EQ(second_number, 333);
	ASSERT_EQ(number_pointer, &raw_value);
	ASSERT_EQ(777, *shared_number);
	ASSERT_EQ(derived_pointer, &derived_object);
}

TEST_F(test_parameter_pack, TestParameterPackCxx11)
{
	int raw_value = 666;
	auto shared_value = std::make_shared<int>(777);
	derived derived_object;

	auto&& pack = storage::parameter_pack_legacy(25, 333, &raw_value, shared_value, &derived_object);

	int first_number = 0;
	int second_number = 0;
	int* number_pointer = nullptr;
	std::shared_ptr<int> shared_number;
	derived* derived_pointer = nullptr;
	pack.get_pack(first_number, second_number, number_pointer, shared_number, derived_pointer);

	ASSERT_EQ(first_number, 25);
	ASSERT_EQ(second_number, 333);
	ASSERT_EQ(number_pointer, &raw_value);
	ASSERT_EQ(777, *shared_number);
	ASSERT_EQ(derived_pointer, &derived_object);
}

TEST_F(test_parameter_pack, TestNestedParameterPack)
{
	auto pack1 = storage::parameter_pack(42, "hello"s, 3.14);
	ASSERT_EQ(pack1.size(), 3);

	auto pack2 = storage::parameter_pack(pack1);
	ASSERT_EQ(pack2.size(), 3);

	auto temp = storage::parameter_pack(100, 200);
	auto pack3 = storage::parameter_pack(std::move(temp));
	ASSERT_EQ(pack3.size(), 2);

	auto&& [number, text, real] = pack1.get_pack<int, std::string, double>();
	ASSERT_EQ(number, 42);
	ASSERT_EQ(text, "hello"s);
	ASSERT_DOUBLE_EQ(real, 3.14);
}

TEST_F(test_parameter_pack, TestNestedParameterPackMove)
{
	auto temp = storage::parameter_pack(1, 2, 3, 4, 5);
	auto pack = std::move(temp);
	ASSERT_EQ(pack.size(), 5);
}

TEST_F(test_parameter_pack, TestNestedParameterPackCopy)
{
	auto pack1 = storage::parameter_pack(42, "hello"s, 3.14);
	auto pack2 = pack1;
	ASSERT_EQ(pack2.size(), 3);
}

TEST_F(test_parameter_pack, TestParameterPackCopySemantics)
{
	auto pack1 = storage::parameter_pack(10, 20, 30);
	auto pack2 = storage::parameter_pack(40, 50);
	pack2 = pack1;
	ASSERT_EQ(pack2.size(), 3);

	auto&& [first, second, third] = pack2.get_pack<int, int, int>();
	ASSERT_EQ(first, 10);
	ASSERT_EQ(second, 20);
	ASSERT_EQ(third, 30);
}

TEST_F(test_parameter_pack, TestParameterPackCopyMoveSemantics)
{
	auto pack3 = storage::parameter_pack("test"s, 99);
	auto pack4 = storage::parameter_pack(1);
	pack4 = std::move(pack3);
	ASSERT_EQ(pack4.size(), 2);

	auto&& [text, number] = pack4.get_pack<std::string, int>();
	ASSERT_EQ(text, "test"s);
	ASSERT_EQ(number, 99);
}

TEST_F(test_parameter_pack, MutableArrayIsRejected)
{
	using character_buffer = char[16];
	using number_buffer = int[4];

	const bool constructs_from_buffer = std::is_constructible_v<storage::parameter_pack, character_buffer&>;
	const bool constructs_from_later_buffer = std::is_constructible_v<storage::parameter_pack, int, number_buffer&>;

	ASSERT_FALSE(constructs_from_buffer);
	ASSERT_FALSE(constructs_from_later_buffer);
}

TEST_F(test_parameter_pack, ConstArrayIsAccepted)
{
	using literal = const char[5];

	const bool constructs_from_literal = std::is_constructible_v<storage::parameter_pack, literal&>;

	ASSERT_TRUE(constructs_from_literal);
}

} // namespace framework_tests
