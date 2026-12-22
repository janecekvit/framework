#include "janecekvit/storage/parameter_pack.h"

#include <gtest/gtest.h>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

using namespace janecekvit;
using namespace std::string_literals;

namespace framework_tests
{
namespace
{
struct derived_pack : storage::parameter_pack
{
	using storage::parameter_pack::parameter_pack;
};

struct pack_command
{
	pack_command(storage::parameter_pack values)
		: arguments(std::move(values))
	{
	}

	storage::parameter_pack arguments;
};

template <class... _Types>
concept gives_pack = requires(const storage::parameter_pack& pack) { pack.get_pack<_Types...>(); };

class test_parameter_pack : public ::testing::Test
{
};

TEST_F(test_parameter_pack, get_pack_returns_values_in_order_of_insertion)
{
	int number = 666;
	const auto shared_number = std::make_shared<int>(777);
	const storage::parameter_pack pack(25, "text"s, &number, shared_number);

	const auto [first, text, pointer, shared] = pack.get_pack<int, std::string, int*, std::shared_ptr<int>>();

	ASSERT_EQ(first, 25);
	ASSERT_EQ(text, "text"s);
	ASSERT_EQ(pointer, &number);
	ASSERT_EQ(shared, shared_number);
}

TEST_F(test_parameter_pack, pack_among_arguments_adds_its_values)
{
	const storage::parameter_pack inner(2, "three"s);
	const storage::parameter_pack pack(1, inner, 4);

	ASSERT_EQ((pack.get_pack<int, int, std::string, int>()), std::make_tuple(1, 2, "three"s, 4));
}

TEST_F(test_parameter_pack, copy_of_mutable_pack_holds_its_values)
{
	storage::parameter_pack source(42, "hello"s);
	const storage::parameter_pack copy(source);

	ASSERT_EQ((copy.get_pack<int, std::string>()), std::make_tuple(42, "hello"s));
}

TEST_F(test_parameter_pack, copy_of_derived_pack_through_its_base_holds_its_values)
{
	const derived_pack source(1, "two"s, 3);

	const storage::parameter_pack copy(source);

	ASSERT_EQ((copy.get_pack<int, std::string, int>()), std::make_tuple(1, "two"s, 3));
}

TEST_F(test_parameter_pack, tuple_is_unpacked_into_its_elements)
{
	const storage::parameter_pack pack(1, std::make_tuple(2, "three"s), 4);

	ASSERT_EQ((pack.get_pack<int, int, std::string, int>()), std::make_tuple(1, 2, "three"s, 4));
}

TEST_F(test_parameter_pack, initializer_list_is_unpacked_into_its_elements)
{
	const storage::parameter_pack pack(std::initializer_list<int>{ 1, 2 }, 3.5);

	ASSERT_EQ((pack.get_pack<int, int, double>()), std::make_tuple(1, 2, 3.5));
}

TEST_F(test_parameter_pack, string_literal_is_kept_as_pointer_to_const_char)
{
	const storage::parameter_pack pack("text");

	ASSERT_STREQ(std::get<0>(pack.get_pack<const char*>()), "text");
}

TEST_F(test_parameter_pack, size_counts_values_after_unpacking)
{
	const storage::parameter_pack pack(1, std::make_tuple(2, 3), std::initializer_list<int>{ 4, 5 });

	ASSERT_EQ(pack.size(), size_t{ 5 });
}

TEST_F(test_parameter_pack, get_pack_with_other_count_of_types_throws_invalid_argument)
{
	const storage::parameter_pack pack(1, 2, 3);

	ASSERT_THROW((std::ignore = pack.get_pack<int, int>()), std::invalid_argument);
}

TEST_F(test_parameter_pack, get_pack_with_other_type_throws_invalid_argument)
{
	const storage::parameter_pack pack(1);

	ASSERT_THROW(std::ignore = pack.get_pack<long>(), std::invalid_argument);
}

TEST_F(test_parameter_pack, mutable_array_is_rejected)
{
	using character_buffer = char[16];
	using number_buffer = int[4];

	const bool constructs_from_buffer = std::is_constructible_v<storage::parameter_pack, character_buffer&>;
	const bool constructs_from_later_buffer = std::is_constructible_v<storage::parameter_pack, int, number_buffer&>;

	ASSERT_FALSE(constructs_from_buffer);
	ASSERT_FALSE(constructs_from_later_buffer);
}

TEST_F(test_parameter_pack, class_built_from_pack_can_be_copied)
{
	const pack_command command(storage::parameter_pack(1, "two"s));
	const std::tuple<storage::parameter_pack> packs(storage::parameter_pack(3));

	const pack_command copy = command;
	const auto packs_copy = packs;

	ASSERT_EQ((copy.arguments.get_pack<int, std::string>()), std::make_tuple(1, "two"s));
	ASSERT_EQ(std::get<0>(packs_copy).get_pack<int>(), std::make_tuple(3));
}

TEST_F(test_parameter_pack, tuple_of_references_is_unpacked_into_values)
{
	const int number = 5;

	const storage::parameter_pack pack(std::forward_as_tuple("one"s, number));

	ASSERT_EQ((pack.get_pack<std::string, int>()), std::make_tuple("one"s, 5));
}

TEST_F(test_parameter_pack, empty_pack_gives_empty_tuple)
{
	const storage::parameter_pack empty;
	const storage::parameter_pack filled(1);

	ASSERT_EQ(empty.get_pack<>(), std::tuple<>());
	ASSERT_THROW(std::ignore = filled.get_pack<>(), std::invalid_argument);
}

TEST_F(test_parameter_pack, get_pack_gives_no_references)
{
	static_assert(gives_pack<int, std::string>);
	static_assert(!gives_pack<int, const std::string&>);
}

#if defined(JANECEKVIT_TEST_MOVE_ONLY_PACK_VALUE_IS_REJECTED)
TEST_F(test_parameter_pack, move_only_value_is_rejected)
{
	const storage::parameter_pack pack(std::make_unique<int>(5));
	ASSERT_EQ(pack.size(), size_t{ 1 });
}
#endif

} // namespace
} // namespace framework_tests
