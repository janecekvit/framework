#pragma once

#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/exception.h"

#include <any>
#include <concepts>
#include <cstddef>
#include <functional>
#include <list>
#include <memory>
#include <ranges>
#include <source_location>
#include <span>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace janecekvit::storage
{
/// <summary>
/// Bag of copyable values that the code storing them and the code reading them find by their type alone.
/// </summary>
class heterogeneous_container final
{
public:
	class bad_access : public exception::exception
	{
	public:
		bad_access(const std::type_info& type_info, const std::string& error, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
#if defined(JANECEKVIT_HAS_STD_FORMAT)
			: exception::exception(std::move(location), std::move(thread), "heterogeneous_container: {} with type: {}", error, type_info.name())
#else
			: exception::exception("heterogeneous_container: " + error + " with type: " + type_info.name(), std::move(location), std::move(thread))
#endif
			, _type_info(type_info)
		{
		}

		const std::type_info& type_info() const noexcept
		{
			return _type_info;
		}

	private:
		const std::type_info& _type_info;
	};

public:
	~heterogeneous_container() = default;

	heterogeneous_container() noexcept = default;

	heterogeneous_container(const heterogeneous_container&) = default;

	heterogeneous_container(heterogeneous_container& other)
		: heterogeneous_container(std::as_const(other))
	{
	}

	heterogeneous_container(heterogeneous_container&&) noexcept = default;

	heterogeneous_container& operator=(const heterogeneous_container&) = default;

	heterogeneous_container& operator=(heterogeneous_container&&) noexcept = default;

	template <class... _Args>
		requires(!constraints::mutable_array<_Args> && ...)
	explicit(sizeof...(_Args) == 1) heterogeneous_container(_Args&&... args)
	{
		_insert(std::forward<_Args>(args)...);
	}

	template <class... _Args>
		requires(!constraints::mutable_array<_Args> && ...)
	void emplace(_Args&&... args)
	{
		_insert(std::forward<_Args>(args)...);
	}

	/// <summary>
	/// Stores one value of the type _T constructed from all the arguments.
	/// </summary>
	template <class _T, class _First, class... _Rest>
		requires(std::is_same_v<_T, std::decay_t<_T>> && std::constructible_from<_T, _First, _Rest...>)
	void emplace(_First&& first, _Rest&&... rest)
	{
		_store(_T(std::forward<_First>(first), std::forward<_Rest>(rest)...));
	}

	/// <summary>
	/// Replaces all values of the type _T by one.
	/// </summary>
	template <class _T, class _Value = _T>
		requires(std::is_same_v<_T, std::decay_t<_T>> && std::constructible_from<_T, _Value>)
	void set(_Value&& value)
	{
		_T replacement(std::forward<_Value>(value));
		clear<_T>();
		_store(std::move(replacement));
	}

	/// <summary>
	/// Removes the values of the type _T that match the predicate and returns their number.
	/// </summary>
	template <class _T, class _Predicate>
		requires std::predicate<_Predicate&, const _T&>
	size_t erase_if(_Predicate&& predicate)
	{
		const auto found = _groups.find(_type_key<_T>());
		if (found == _groups.end())
			return 0;

		const auto values = get<_T>();
		std::vector<size_t> kept_positions;
		for (size_t position = 0; position < values.size(); ++position)
		{
			if (!std::invoke(predicate, std::as_const(values[position])))
				kept_positions.emplace_back(position);
		}

		const size_t removed = values.size() - kept_positions.size();
		entries<_T> kept;
		kept.values.reserve(kept_positions.size());
		kept.adopters.reserve(kept_positions.size());
		for (const size_t position : kept_positions)
		{
			kept.values.emplace_back(std::move(values[position]));
			kept.adopters.emplace_back(_entries_of<_T>(found->second).adopters[position]);
		}

		if (kept.values.empty())
			_groups.erase(found);
		else
			kept.adopters.front()(*this, std::move(kept));
		return removed;
	}

	template <class _T = void>
	void clear()
	{
		if constexpr (std::is_same_v<_T, void>)
			_groups.clear();
		else
			_groups.erase(_type_key<_T>());
	}

	template <class _T>
	void reserve(size_t capacity)
	{
		_entries_of<_T>(_group_of<_T>()).values.reserve(capacity);
	}

	template <class _T = void>
	[[nodiscard]] size_t size() const noexcept
	{
		if constexpr (!std::is_same_v<_T, void>)
		{
			const auto found = _groups.find(_type_key<_T>());
			return (found != _groups.end()) ? found->second.size : 0;
		}
		else
		{
			size_t total = 0;
			for (const auto& [key, stored] : _groups)
				total += stored.size;
			return total;
		}
	}

	template <class _T = void>
	[[nodiscard]] bool empty() const noexcept
	{
		return size<_T>() == 0;
	}

	template <class _T>
	[[nodiscard]] bool contains() const noexcept
	{
		return size<_T>() > 0;
	}

	template <class _T>
	[[nodiscard]] const _T& first() const
	{
		return get<_T>(0);
	}

	template <class _T>
	[[nodiscard]] _T& first()
	{
		return get<_T>(0);
	}

	/// <summary>
	/// Pointer to the first value of the type _T, or nullptr when there is none.
	/// </summary>
	template <class _T>
	[[nodiscard]] const _T* find() const
	{
		const auto values = get<_T>();
		return values.empty() ? nullptr : std::addressof(values.front());
	}

	template <class _T>
	[[nodiscard]] _T* find()
	{
		const auto values = get<_T>();
		return values.empty() ? nullptr : std::addressof(values.front());
	}

	/// <summary>
	/// The values of the type _T as a std::span, those of bool as a view of references; valid until the container changes.
	/// </summary>
	template <class _T>
	[[nodiscard]] auto get() const
	{
		return _get<const _T>(*this);
	}

	template <class _T>
	[[nodiscard]] auto get()
	{
		return _get<_T>(*this);
	}

	template <class _T>
	[[nodiscard]] const _T& get(size_t position) const
	{
		return _get<const _T>(*this, position);
	}

	template <class _T>
	[[nodiscard]] _T& get(size_t position)
	{
		return _get<_T>(*this, position);
	}

	template <class _T, class _Callable>
	void visit(_Callable&& callback)
	{
		for (auto& value : get<_T>())
			std::invoke(callback, value);
	}

	template <class _T, class _Callable>
	void visit(_Callable&& callback) const
	{
		for (auto& value : get<_T>())
			std::invoke(callback, value);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	decltype(auto) call_first(_Args&&... args) const
	{
		auto&& function = first<_Func>();
		return std::invoke(function, std::forward<_Args>(args)...);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	decltype(auto) call(size_t position, _Args&&... args) const
	{
		auto&& function = get<_Func>(position);
		return std::invoke(function, std::forward<_Args>(args)...);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	decltype(auto) call_all(_Args&&... args) const
	{
		using result_type = std::invoke_result_t<_Func, _Args...>;
		const auto functions = get<_Func>();
		size_t invoked = 0;
		auto invoke = [&](const _Func& function) -> result_type
		{
			if (++invoked == functions.size())
				return std::invoke(function, std::forward<_Args>(args)...);

			if constexpr (std::is_invocable_v<const _Func&, std::remove_reference_t<_Args>&...>)
				return std::invoke(function, args...);
			else
				return std::invoke(function, _forward_copy<_Args>(args)...);
		};

		if constexpr (std::is_void_v<result_type>)
		{
			for (const auto& function : functions)
				invoke(function);
		}
		else
		{
			std::list<result_type> results = {};
			for (const auto& function : functions)
				results.emplace_back(invoke(function));
			return results;
		}
	}

private:
	struct group
	{
		std::any entries;
		size_t size = 0;
	};

	struct boolean
	{
		explicit boolean(bool stored)
			: value(stored)
		{
		}

		bool value = false;
	};

	template <class _T>
	using stored_type = std::conditional_t<std::is_same_v<std::remove_cv_t<_T>, bool>, boolean, std::remove_cv_t<_T>>;

	template <class _T>
	struct entries
	{
		std::vector<stored_type<_T>> values;
		std::vector<void (*)(heterogeneous_container&, entries&&)> adopters;
	};

	template <class... _Args>
	void _insert(_Args&&... args)
	{
		auto process = [&](auto&& value)
		{
			using argument_type = std::decay_t<decltype(value)>;
			if constexpr (constraints::is_tuple_v<argument_type>)
			{
				std::apply([&](auto&&... tuple_args)
					{
						_insert(std::forward<decltype(tuple_args)>(tuple_args)...);
					},
					std::forward<decltype(value)>(value));
			}
			else if constexpr (constraints::is_initializer_list_v<argument_type>)
			{
				for (auto&& element : value)
					_insert(std::forward<decltype(element)>(element));
			}
			else
			{
				_store(std::forward<decltype(value)>(value));
			}
		};

		(process(std::forward<_Args>(args)), ...);
	}

	template <class _Value>
	void _store(_Value&& value)
	{
		using value_type = std::decay_t<_Value>;
		if constexpr (std::is_copy_constructible_v<value_type>)
		{
			auto& stored = _group_of<value_type>();
			auto& [values, adopters] = _entries_of<value_type>(stored);
			adopters.resize(values.size() + 1);
			adopters.back() = &_adopt<value_type>;
			values.emplace_back(std::forward<_Value>(value));
			stored.size = values.size();
		}
		else
		{
			static_assert(constraints::always_false_v<value_type>, "heterogeneous_container stores only values that can be copied");
		}
	}

	template <class _Arg>
	static decltype(auto) _forward_copy(std::remove_reference_t<_Arg>& arg)
	{
		if constexpr (std::is_lvalue_reference_v<_Arg>)
			return (arg);
		else
			return std::remove_cvref_t<_Arg>(arg);
	}

	template <class _T>
	group& _group_of()
	{
		auto found = _groups.find(_type_key<_T>());
		if (found == _groups.end())
			found = _groups.emplace(_type_key<_T>(), group{ entries<_T>() }).first;
		return found->second;
	}

	template <class _T>
	static void _adopt(heterogeneous_container& container, entries<_T>&& kept)
	{
		const size_t size = kept.values.size();
		container.clear<_T>();
		container._groups.emplace(_type_key<_T>(), group{ std::move(kept), size });
	}

	template <class _T, class _Group>
	static auto& _entries_of(_Group& stored)
	{
		return *std::any_cast<entries<std::remove_cv_t<_T>>>(std::addressof(stored.entries));
	}

	template <class _T, class _Container>
	static auto _get(_Container& container)
	{
		std::span<std::conditional_t<std::is_const_v<_T>, const stored_type<_T>, stored_type<_T>>> values;
		if (const auto found = container._groups.find(_type_key<_T>()); found != container._groups.end())
			values = _entries_of<_T>(found->second).values;

		if constexpr (std::is_same_v<stored_type<_T>, boolean>)
			return std::views::transform(values, &boolean::value);
		else
			return values;
	}

	template <class _T, class _Container>
	static _T& _get(_Container& container, size_t position)
	{
		const auto values = _get<_T>(container);
		if (values.empty())
			throw bad_access(typeid(_T), "Cannot find type in container.");

		if (values.size() <= position)
			throw bad_access(typeid(_T), "Cannot retrieve value on position " + std::to_string(position));

		return values[position];
	}

	template <class _T>
	static std::type_index _type_key() noexcept
	{
		return typeid(_T);
	}

	std::unordered_map<std::type_index, group> _groups;
};

} // namespace janecekvit::storage
