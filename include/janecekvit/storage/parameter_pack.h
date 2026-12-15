#pragma once

#include "janecekvit/constraints/constraints.h"

#include <any>
#include <list>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>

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
public:
	using parameters = std::list<std::any>;

	parameter_pack() = default;
	virtual ~parameter_pack() = default;

	parameter_pack(const parameter_pack&) = default;
	parameter_pack(parameter_pack&&) = default;
	parameter_pack& operator=(const parameter_pack&) = default;
	parameter_pack& operator=(parameter_pack&&) = default;

	template <class... _Args>
		requires(!constraints::mutable_array<_Args> && ...)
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

		auto position = _arguments.begin();
		return _deserialize<_Args...>(position);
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
			if constexpr (std::is_same_v<value_type, parameter_pack>)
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

#if defined(__legacy)

class parameter_pack_legacy
{
private:
	class parameter_base
	{
	public:
		virtual ~parameter_base() = default;

		template <class _T>
		const _T& get() const;
	};

	template <class _T>
	class parameter : public virtual parameter_base
	{
	public:
		explicit parameter(const _T& value)
			: _value(value)
		{
		}

		const _T& get() const
		{
			return _value;
		}

	private:
		_T _value = {};
	};

public:
	using Parameters = std::list<std::shared_ptr<parameter_base>>;
	parameter_pack_legacy() = default;
	virtual ~parameter_pack_legacy() = default;

	template <class... _Args>
	parameter_pack_legacy(
		const _Args&... args)
	{
		_serialize(args...);
	}

	template <class... _Args>
	JANECEKVIT_CONSTEXPR_CPP23 void get_pack(
		_Args&... args) const
	{
		if (_arguments.size() != sizeof...(_Args))
			throw std::invalid_argument("Bad number of input arguments!");

		auto remaining_arguments = _arguments;
		_deserialize(remaining_arguments, args...);
	}

protected:
	template <class _T>
	JANECEKVIT_CONSTEXPR_CPP23 void _serialize(
		const _T& first)
	{
		static_assert(std::is_copy_constructible_v<_T>, "Cannot assign <_T> type, because isn't CopyConstructible!");
		_arguments.emplace_back(std::make_shared<parameter<_T>>(first));
	}

	template <class _T, class... _Rest>
	JANECEKVIT_CONSTEXPR_CPP23 void _serialize(
		const _T& first,
		const _Rest&... rest)
	{
		_serialize(first);
		_serialize(rest...);
	}

	template <class _T>
	JANECEKVIT_CONSTEXPR_CPP23 void _deserialize(
		Parameters& args,
		_T& first) const
	{
		static_assert(std::is_copy_constructible_v<_T>, "Cannot assign <_T> type, because isn't CopyConstructible!");
		first = args.front()->get<_T>();
		args.pop_front();
	}

	template <class _T, class... _Rest>
	JANECEKVIT_CONSTEXPR_CPP23 void _deserialize(
		Parameters& args,
		_T& first,
		_Rest&... rest) const
	{
		_deserialize(args, first);
		_deserialize(args, rest...);
	}

	Parameters _arguments;
};

template <class _T>
const _T& parameter_pack_legacy::parameter_base::get() const
{
	using retrieved_type = std::remove_cvref_t<decltype(std::declval<parameter<_T>>().get())>;
	static_assert(std::is_same_v<_T, retrieved_type>, "Cannot cast templated return type <_T> to the derived class \"parameter.<_T>Get()\" type!");

	return dynamic_cast<const parameter<_T>&>(*this).get();
}

#endif

#undef JANECEKVIT_CONSTEXPR_CPP23

} // namespace janecekvit::storage
