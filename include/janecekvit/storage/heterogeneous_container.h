#pragma once

#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/exception.h"

#include <any>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <ranges>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace janecekvit::storage
{
/// <summary>
/// Bag of copyable values that the code storing them and the code reading them find by their type alone.
/// </summary>
template <class... _UserDefinedTypes>
class heterogeneous_container final
{
public:
	using default_known_types = std::variant<
		bool, short, unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long, float, double, std::byte,
		char, char*, const char*, wchar_t, wchar_t*, const wchar_t*, std::string, std::wstring, std::u8string, std::u16string, std::u32string>;

	using known_types = std::conditional_t<
		sizeof...(_UserDefinedTypes) == 0,
		default_known_types,
		constraints::unify_variant_t<default_known_types, std::variant<_UserDefinedTypes...>>>;

	template <typename _T>
	static constexpr bool is_known_type = constraints::is_type_in_variant_v<_T, known_types>;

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

		bad_access(const std::type_info& type_info, const std::exception& ex, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
			: bad_access(type_info, std::string(ex.what()), std::move(location), std::move(thread))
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
	class item
	{
		friend class heterogeneous_container;

	public:
		~item() = default;

		item(const item&) = default;

		item(item&&) = default;

		/// <summary>
		/// Throws bad_access when the other item holds a value of another type.
		/// </summary>
		item& operator=(const item& other)
		{
			return *this = item(other);
		}

		item& operator=(item&& other)
		{
			if (*_type != *other._type)
				throw bad_access(*other._type, std::string("Cannot assign to item of type ") + _type->name());

			if (this != std::addressof(other))
			{
				_type = other._type;
				_value = std::move(other._value);
			}
			return *this;
		}

		item(item& other)
			: item(std::as_const(other))
		{
		}

		template <typename _T>
			requires is_known_type<std::decay_t<_T>> && (!constraints::mutable_array<_T>)
		item(_T&& value)
			: _type(std::addressof(typeid(std::decay_t<_T>)))
			, _value(std::in_place_type<known_types>, std::in_place_type<std::decay_t<_T>>, std::forward<_T>(value))
		{
		}

		template <typename _T>
			requires(!is_known_type<std::decay_t<_T>> && !constraints::mutable_array<_T>)
		item(_T&& value)
			: _type(std::addressof(typeid(std::decay_t<_T>)))
			, _value(std::in_place_type<std::any>, std::in_place_type<std::decay_t<_T>>, std::forward<_T>(value))
		{
		}

		template <typename _T>
		[[nodiscard]] constexpr bool is_type() const
		{
			return typeid(_T) == *_type;
		}

		template <typename _T>
		constexpr auto& get()
		{
			return const_cast<_T&>(std::as_const(*this).template get<_T>());
		}

		template <typename _T>
		constexpr const auto& get() const
		{
			using value_type = std::remove_cv_t<_T>;
			if constexpr (heterogeneous_container::is_known_type<value_type>)
				return std::as_const(std::get<value_type>(std::get<known_types>(_value)));
			else
				return std::any_cast<const value_type&>(std::get<std::any>(_value));
		}

	private:
		const std::type_info* _type;
		std::variant<known_types, std::any> _value;
	};

private:
	using container = std::unordered_map<std::type_index, std::vector<item>>;

public:
	template <bool _IsConst>
	class base_iterator
	{
	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = item;
		using difference_type = std::ptrdiff_t;
		using pointer = std::conditional_t<_IsConst, const item*, item*>;
		using reference = std::conditional_t<_IsConst, const item&, item&>;

		using container_iterator = std::conditional_t<_IsConst,
			typename container::const_iterator,
			typename container::iterator>;

	public:
		base_iterator() = default;

		base_iterator(container_iterator it, container_iterator end, size_t index = 0)
			: _map_it(it)
			, _map_end(end)
			, _vector_index(index)
		{
			while (_map_it != _map_end && _map_it->second.empty())
				++_map_it;
		}

		reference operator*() const noexcept
		{
			return _map_it->second[_vector_index];
		}

		pointer operator->() const noexcept
		{
			return &(_map_it->second[_vector_index]);
		}

		base_iterator& operator++() noexcept
		{
			if (++_vector_index >= _map_it->second.size())
			{
				do
				{
					if (++_map_it == _map_end)
					{
						_vector_index = 0;
						return *this;
					}
				} while (_map_it->second.empty());
				_vector_index = 0;
			}
			return *this;
		}

		base_iterator operator++(int) noexcept
		{
			auto tmp = *this;
			++(*this);
			return tmp;
		}

		bool operator==(const base_iterator& other) const noexcept
		{
			return _map_it == other._map_it && _vector_index == other._vector_index;
		}

	private:
		container_iterator _map_it{};
		container_iterator _map_end{};
		size_t _vector_index = 0;
	};

	using iterator = base_iterator<false>;
	using const_iterator = base_iterator<true>;

public:
	~heterogeneous_container() = default;

	heterogeneous_container() noexcept = default;

	heterogeneous_container(const heterogeneous_container&) = default;

	heterogeneous_container(heterogeneous_container& other)
		: heterogeneous_container(std::as_const(other))
	{
	}

	heterogeneous_container(heterogeneous_container&&) noexcept = default;

	heterogeneous_container& operator=(const heterogeneous_container& other)
	{
		_values = container(other._values);
		return *this;
	}

	heterogeneous_container& operator=(heterogeneous_container&&) noexcept = default;

	template <class... _Args>
		requires(!constraints::mutable_array<_Args> && ...)
	constexpr explicit(sizeof...(_Args) == 1) heterogeneous_container(_Args&&... args)
	{
		_insert(std::forward<_Args>(args)...);
	}

	template <class... _Args>
		requires(!constraints::mutable_array<_Args> && ...)
	constexpr void emplace(_Args&&... args)
	{
		_insert(std::forward<_Args>(args)...);
	}

	/// <summary>
	/// Stores one value of the type _T constructed from all the arguments.
	/// </summary>
	template <class _T, class _First, class... _Rest>
		requires(std::is_same_v<_T, std::decay_t<_T>> && !std::is_same_v<_T, _First> && std::constructible_from<_T, _First, _Rest...>)
	constexpr void emplace(_First&& first, _Rest&&... rest)
	{
		_insert(_T(std::forward<_First>(first), std::forward<_Rest>(rest)...));
	}

	/// <summary>
	/// Replaces all values of the type _T by one.
	/// </summary>
	template <class _T, class _Value = _T>
		requires(std::is_same_v<_T, std::decay_t<_T>> && std::constructible_from<_T, _Value>)
	constexpr void set(_Value&& value)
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
	constexpr size_t erase_if(_Predicate&& predicate)
	{
		const auto storage = _values.find(_type_key<_T>());
		if (storage == _values.end())
			return 0;

		const size_t removed = std::erase_if(storage->second, [&predicate](const item& element)
			{
				return std::invoke(predicate, _get_item<_T>(element));
			});

		auto remaining = _values.extract(storage);
		if (!remaining.mapped().empty())
		{
			remaining.key() = *remaining.mapped().front()._type;
			_values.insert(std::move(remaining));
		}
		return removed;
	}

	template <class _T = void>
	constexpr void clear()
	{
		if constexpr (std::is_same_v<_T, void>)
			_values.clear();
		else
			_values.erase(_type_key<_T>());
	}

	template <class _T>
	constexpr void reserve(size_t capacity)
	{
		_values[_type_key<_T>()].reserve(capacity);
	}

	template <class _T = void>
	[[nodiscard]] constexpr size_t size() const noexcept
	{
		if constexpr (!std::is_same_v<_T, void>)
		{
			auto storage = _values.find(_type_key<_T>());
			return (storage != _values.end()) ? storage->second.size() : 0;
		}
		else
		{
			size_t total = 0;
			for (const auto& [key, items] : _values)
				total += items.size();
			return total;
		}
	}

	template <class _T = void>
	[[nodiscard]] constexpr bool empty() const noexcept
	{
		return size<_T>() == 0;
	}

	template <class _T>
	[[nodiscard]] constexpr bool contains() const noexcept
	{
		return size<_T>() > 0;
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) first() const
	{
		return get<_T>(0);
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) first()
	{
		return get<_T>(0);
	}

	/// <summary>
	/// Pointer to the first value of the type _T, or nullptr when there is none.
	/// </summary>
	template <class _T>
	[[nodiscard]] constexpr const _T* find() const
	{
		const auto storage = _get_storage_by_find<_T>();
		return storage.empty() ? nullptr : std::addressof(_get_item<_T>(storage.front()));
	}

	template <class _T>
	[[nodiscard]] constexpr _T* find()
	{
		return const_cast<_T*>(std::as_const(*this).template find<_T>());
	}

	/// <summary>
	/// View of the values of the type _T; it is valid until the container changes.
	/// </summary>
	template <class _T>
	[[nodiscard]] constexpr auto values() const
	{
		return std::views::transform(_get_storage_by_find<_T>(), [](const item& element) -> const _T&
			{
				return _get_item<_T>(element);
			});
	}

	template <class _T>
	[[nodiscard]] constexpr auto values()
	{
		return std::views::transform(_get_storage_by_find<_T>(), [](const item& element) -> _T&
			{
				return const_cast<_T&>(_get_item<_T>(element));
			});
	}

	template <class _T>
	[[nodiscard]] constexpr auto get() const
	{
		const auto stored = values<_T>();
		return std::list<std::reference_wrapper<const _T>>(stored.begin(), stored.end());
	}

	template <class _T>
	[[nodiscard]] constexpr auto get()
	{
		const auto stored = values<_T>();
		return std::list<std::reference_wrapper<_T>>(stored.begin(), stored.end());
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) get(size_t position) const
	{
		return _get<_T>(position);
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) get(size_t position)
	{
		return _get<_T>(position);
	}

	template <class _T, class _Callable>
	constexpr void visit(_Callable&& callback)
	{
		for (auto& value : values<_T>())
			std::invoke(callback, value);
	}

	template <class _T, class _Callable>
	constexpr void visit(_Callable&& callback) const
	{
		for (auto& value : values<_T>())
			std::invoke(callback, value);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	constexpr decltype(auto) call_first(_Args&&... args) const
	{
		auto&& function = first<_Func>();
		return std::invoke(function, std::forward<_Args>(args)...);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	constexpr decltype(auto) call(size_t position, _Args&&... args) const
	{
		auto&& function = get<_Func>(position);
		return std::invoke(function, std::forward<_Args>(args)...);
	}

	template <class _Func, class... _Args>
		requires std::is_invocable_r_v<std::invoke_result_t<_Func, _Args...>, _Func, _Args...>
	constexpr decltype(auto) call_all(_Args&&... args) const
	{
		using result_type = std::invoke_result_t<_Func, _Args...>;
		const auto functions = _get_storage_by_find<_Func>();
		size_t invoked = 0;
		auto invoke = [&](const item& element) -> result_type
		{
			const auto& function = _get_item<_Func>(element);
			if (++invoked == functions.size())
				return std::invoke(function, std::forward<_Args>(args)...);

			if constexpr (std::is_invocable_v<const _Func&, std::remove_reference_t<_Args>&...>)
				return std::invoke(function, args...);
			else
				return std::invoke(function, _forward_copy<_Args>(args)...);
		};

		if constexpr (std::is_void_v<result_type>)
		{
			for (auto&& element : functions)
				invoke(element);
		}
		else
		{
			std::list<result_type> results = {};
			for (auto&& element : functions)
				results.emplace_back(invoke(element));
			return results;
		}
	}

	iterator begin() noexcept
	{
		return iterator(_values.begin(), _values.end());
	}

	const_iterator begin() const noexcept
	{
		return const_iterator(_values.cbegin(), _values.cend());
	}

	const_iterator cbegin() const noexcept
	{
		return begin();
	}

	iterator end() noexcept
	{
		return iterator(_values.end(), _values.end());
	}

	const_iterator end() const noexcept
	{
		return const_iterator(_values.cend(), _values.cend());
	}

	const_iterator cend() const noexcept
	{
		return end();
	}

private:
	template <class... _Args>
	constexpr void _insert(_Args&&... args)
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
	constexpr void _store(_Value&& value)
	{
		using value_type = std::decay_t<_Value>;
		if constexpr (std::is_copy_constructible_v<value_type>)
			_values[_type_key<value_type>()].emplace_back(std::forward<_Value>(value));
		else
			static_assert(constraints::always_false_v<value_type>, "heterogeneous_container stores only values that can be copied");
	}

	template <class _Arg>
	static constexpr decltype(auto) _forward_copy(std::remove_reference_t<_Arg>& arg)
	{
		if constexpr (std::is_lvalue_reference_v<_Arg>)
			return (arg);
		else
			return std::remove_cvref_t<_Arg>(arg);
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) _get(size_t position) const
	{
		const auto storage = _get_storage_by_find<_T>();
		if (storage.empty())
			throw bad_access(typeid(_T), "Cannot find type in container.");

		if (storage.size() <= position)
			throw bad_access(typeid(_T), "Cannot retrieve value on position " + std::to_string(position));

		return _get_item<_T>(storage[position]);
	}

	template <class _T>
	[[nodiscard]] constexpr decltype(auto) _get(size_t position)
	{
		return const_cast<_T&>(std::as_const(*this).template _get<_T>(position));
	}

	template <class _T>
	static constexpr const _T& _get_item(const item& element)
	{
		try
		{
			return element.template get<_T>();
		}
		catch (const std::bad_variant_access& ex)
		{
			throw bad_access(typeid(_T), ex);
		}
		catch (const std::bad_any_cast& ex)
		{
			throw bad_access(typeid(_T), ex);
		}
	}

	template <typename _T>
	constexpr std::span<const item> _get_storage_by_find() const
	{
		auto storage = _values.find(_type_key<_T>());
		if (storage == _values.end())
			return {};
		return storage->second;
	}

	template <typename _T>
	static std::type_index _type_key() noexcept
	{
		return typeid(_T);
	}

	container _values;
};

} // namespace janecekvit::storage
