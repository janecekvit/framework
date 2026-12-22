#pragma once

#include "janecekvit/constraints/constraints.h"

#include <any>
#include <concepts>
#include <list>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#if __cplusplus >= 202302L
#define JANECEKVIT_CONSTEXPR_CPP23 constexpr
#else
#define JANECEKVIT_CONSTEXPR_CPP23
#endif

namespace janecekvit::storage
{

/// <summary>
/// Type-erased list of values of any copyable types, read back later as a std::tuple.
/// </summary>
class parameter_pack
{
	template <class _Arg>
	static constexpr bool _is_storable = !constraints::mutable_array<_Arg> && std::disjunction_v<std::is_base_of<parameter_pack, std::decay_t<_Arg>>, std::is_copy_constructible<std::decay_t<_Arg>>>;

public:
	using parameters = std::list<std::any>;

	parameter_pack() = default;
	virtual ~parameter_pack() = default;

	parameter_pack(const parameter_pack&) = default;
	parameter_pack(parameter_pack&&) = default;
	parameter_pack& operator=(const parameter_pack&) = default;
	parameter_pack& operator=(parameter_pack&&) = default;

	template <class... _Args>
		requires(_is_storable<_Args> && ...)
	constexpr parameter_pack(_Args&&... args)
	{
		_insert(std::forward<_Args>(args)...);
	}

	/// <summary>
	/// Returns copies of the packed values; throws std::invalid_argument when their count or a type does not match _Args.
	/// </summary>
	template <class... _Args>
	[[nodiscard]] JANECEKVIT_CONSTEXPR_CPP23 std::tuple<_Args...> get_pack() const
	{
		if (_arguments.size() != sizeof...(_Args))
			throw std::invalid_argument("Bad number of input arguments!");

		if constexpr (sizeof...(_Args) == 0)
		{
			return {};
		}
		else
		{
			auto position = _arguments.begin();
			return _deserialize<_Args...>(position);
		}
	}

	[[nodiscard]] size_t size() const noexcept
	{
		return _arguments.size();
	}

protected:
	template <class... _Args>
	JANECEKVIT_CONSTEXPR_CPP23 void _insert(_Args&&... args)
	{
		auto process = [&](auto&& value)
		{
			using value_type = std::decay_t<decltype(value)>;
			if constexpr (std::derived_from<value_type, parameter_pack>)
			{
				for (const auto& item : value._arguments)
					_arguments.emplace_back(item);
			}
			else if constexpr (constraints::is_tuple_v<value_type>)
			{
				std::apply([&](auto&&... tuple_args)
					{
						_insert(std::forward<decltype(tuple_args)>(tuple_args)...);
					},
					std::forward<decltype(value)>(value));
			}
			else if constexpr (constraints::is_initializer_list_v<value_type>)
			{
				for (auto&& item : value)
					_insert(std::forward<decltype(item)>(item));
			}
			else
			{
				_arguments.emplace_back(std::make_any<value_type>(std::forward<decltype(value)>(value)));
			}
		};

		(process(std::forward<_Args>(args)), ...);
	}

	template <class _T, class... _Rest>
	[[nodiscard]] JANECEKVIT_CONSTEXPR_CPP23 std::tuple<_T, _Rest...> _deserialize(typename parameters::const_iterator& position) const
	{
		try
		{
			_T value = std::any_cast<_T>(*position);
			++position;

			if constexpr (sizeof...(_Rest) > 0)
				return std::tuple_cat(std::make_tuple(value), _deserialize<_Rest...>(position));
			else
				return std::make_tuple(value);
		}
		catch (const std::bad_any_cast& ex)
		{
			throw std::invalid_argument("Wrong input type: " + std::string(ex.what()));
		}
	}

private:
	parameters _arguments;
};

#undef JANECEKVIT_CONSTEXPR_CPP23

} // namespace janecekvit::storage
