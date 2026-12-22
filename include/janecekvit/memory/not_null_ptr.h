#pragma once

#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/exception.h"

#include <compare>
#include <concepts>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <variant>

namespace janecekvit::memory
{

/// <summary>
/// Tag for an owning raw pointer in not_null_ptr: the last copy deletes it by std::default_delete.
/// </summary>
struct owning_t
{
	explicit owning_t() = default;
};

inline constexpr owning_t owning{};

/// <summary>
/// Tag for a non-owning raw pointer in not_null_ptr: the pointer is never deleted.
/// </summary>
struct non_owning_t
{
	explicit non_owning_t() = default;
};

inline constexpr non_owning_t non_owning{};

/// <summary>
/// Raw or smart pointer that is never null.
/// A raw pointer states its ownership by memory::owning, memory::non_owning, nullptr or a custom deleter.
/// </summary>
template <constraints::pointer_type _Type>
class [[nodiscard]] not_null_ptr
{
	template <constraints::pointer_type>
	friend class not_null_ptr;

	using deleter_type = std::conditional_t<std::is_pointer_v<_Type>, std::shared_ptr<const volatile void>, std::monostate>;

public:
	not_null_ptr() = delete;
	not_null_ptr(std::nullptr_t) = delete;
	not_null_ptr& operator=(std::nullptr_t) = delete;

	template <typename _Fwd>
		requires(constraints::is_shared_ptr_v<std::decay_t<_Fwd>> || constraints::is_unique_ptr_v<std::decay_t<_Fwd>>) && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr)
		: _pointer(std::forward<_Fwd>(ptr))
	{
		if (!_pointer)
			throw exception::exception("Null pointer assignment to not_null_ptr");
	}

	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	[[deprecated("not_null_ptr(raw) deletes the pointer; pass memory::owning, memory::non_owning or a deleter")]] constexpr explicit not_null_ptr(_Fwd&& ptr)
		: not_null_ptr(std::forward<_Fwd>(ptr), owning)
	{
	}

	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, owning_t)
		: not_null_ptr(std::forward<_Fwd>(ptr), std::default_delete<std::remove_pointer_t<_Type>>())
	{
	}

	template <typename _Fwd, typename _Deleter>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type> && std::is_convertible_v<_Type, const volatile void*> && std::invocable<_Deleter&, _Type&>
	constexpr explicit not_null_ptr(_Fwd&& ptr, _Deleter deleter)
		: _pointer(std::forward<_Fwd>(ptr))
	{
		if (!_pointer)
			throw exception::exception("Null pointer assignment to not_null_ptr");

		_deleter = deleter_type(_pointer, std::move(deleter));
	}

	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, non_owning_t)
		: not_null_ptr(std::forward<_Fwd>(ptr), nullptr)
	{
	}

	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, std::nullptr_t)
		: _pointer(std::forward<_Fwd>(ptr))
	{
		if (!_pointer)
			throw exception::exception("Null pointer assignment to not_null_ptr");
	}

	template <constraints::pointer_type _Other>
		requires(!std::same_as<_Other, _Type>) && (std::is_pointer_v<_Other> == std::is_pointer_v<_Type>) && std::convertible_to<const _Other&, _Type>
	constexpr not_null_ptr(const not_null_ptr<_Other>& other) noexcept(std::is_nothrow_constructible_v<_Type, const _Other&>)
		: _pointer(other._pointer)
		, _deleter(other._deleter)
	{
	}

	constexpr not_null_ptr(const not_null_ptr&) = default;
	constexpr not_null_ptr(not_null_ptr&&) noexcept
		requires constraints::is_unique_ptr_v<_Type>
	= delete;

	constexpr not_null_ptr& operator=(const not_null_ptr&) = default;
	constexpr not_null_ptr& operator=(not_null_ptr&&) noexcept
		requires constraints::is_unique_ptr_v<_Type>
	= delete;

	~not_null_ptr() = default;

	not_null_ptr& operator++() = delete;
	not_null_ptr& operator--() = delete;
	not_null_ptr operator++(int) = delete;
	not_null_ptr operator--(int) = delete;
	not_null_ptr& operator+=(std::ptrdiff_t) = delete;
	not_null_ptr& operator-=(std::ptrdiff_t) = delete;
	void operator[](std::ptrdiff_t) const = delete;

	friend void swap(not_null_ptr<_Type>& lhs, not_null_ptr<_Type>& rhs) noexcept
	{
		std::swap(lhs._pointer, rhs._pointer);
		std::swap(lhs._deleter, rhs._deleter);
	}

	[[nodiscard]] constexpr const _Type& get() const noexcept
	{
		return _pointer;
	}

	constexpr _Type operator->() const noexcept
		requires std::is_pointer_v<_Type>
	{
		return _pointer;
	}

	constexpr auto operator->() const noexcept(noexcept(std::declval<const _Type&>().operator->()))
		requires(!std::is_pointer_v<_Type>)
	{
		return _pointer.operator->();
	}

	[[nodiscard]] constexpr decltype(auto) operator*() const noexcept(noexcept(*std::declval<_Type>()))
	{
		return *_pointer;
	}

	constexpr operator _Type() const noexcept(std::is_nothrow_copy_constructible_v<_Type>)
		requires std::copy_constructible<_Type>
	{
		return _pointer;
	}

	constexpr bool operator==(std::nullptr_t) const noexcept
	{
		return false;
	}

	constexpr bool operator==(const not_null_ptr& other) const noexcept
	{
		if constexpr (std::is_pointer_v<_Type>)
			return _pointer == other._pointer;
		else
			return std::to_address(_pointer) == std::to_address(other._pointer);
	}

	constexpr auto operator<=>(const not_null_ptr& other) const noexcept
		requires(!std::is_function_v<std::remove_pointer_t<_Type>>)
	{
		return std::compare_three_way{}(std::to_address(_pointer), std::to_address(other._pointer));
	}

private:
	_Type _pointer;
	deleter_type _deleter;
};

template <typename _Type>
not_null_ptr(_Type) -> not_null_ptr<_Type>;

template <typename _Type, typename _Ownership>
	requires std::is_pointer_v<_Type>
not_null_ptr(_Type, _Ownership) -> not_null_ptr<_Type>;

template <constraints::pointer_type _Type, typename _Fwd>
	requires(!std::is_pointer_v<_Type>)
inline constexpr not_null_ptr<_Type> make_required(_Fwd&& ptr)
{
	return not_null_ptr<_Type>(std::forward<_Fwd>(ptr));
}

template <constraints::pointer_type _Type, typename _Fwd>
	requires std::is_pointer_v<_Type>
[[deprecated("make_required(raw) deletes the pointer; pass memory::owning, memory::non_owning or a deleter")]] inline constexpr not_null_ptr<_Type> make_required(_Fwd&& ptr)
{
	return not_null_ptr<_Type>(std::forward<_Fwd>(ptr), owning);
}

template <constraints::pointer_type _Type, typename _Fwd, typename _Ownership>
	requires std::is_pointer_v<_Type> && std::constructible_from<not_null_ptr<_Type>, _Fwd, _Ownership>
inline constexpr not_null_ptr<_Type> make_required(_Fwd&& ptr, _Ownership&& ownership)
{
	return not_null_ptr<_Type>(std::forward<_Fwd>(ptr), std::forward<_Ownership>(ownership));
}

template <typename _PointerType, typename... _Args>
	requires(
				std::same_as<_PointerType, std::unique_ptr<typename std::pointer_traits<_PointerType>::element_type>> ||
				std::same_as<_PointerType, std::shared_ptr<typename std::pointer_traits<_PointerType>::element_type>>) &&
			std::constructible_from<typename std::pointer_traits<_PointerType>::element_type, _Args...>
inline constexpr not_null_ptr<_PointerType> make_not_null_ptr(_Args&&... args)
{
	using pointee_type = typename std::pointer_traits<_PointerType>::element_type;
	if constexpr (std::is_same_v<_PointerType, std::unique_ptr<pointee_type>>)
	{
		return not_null_ptr(std::make_unique<pointee_type>(std::forward<_Args>(args)...));
	}
	else if constexpr (std::is_same_v<_PointerType, std::shared_ptr<pointee_type>>)
	{
		return not_null_ptr(std::make_shared<pointee_type>(std::forward<_Args>(args)...));
	}
	else
	{
		static_assert(constraints::always_false_v<_PointerType>,
			"Unsupported smart pointer type for in-place construction");
	}
}

template <typename _Pointee, typename... _Args>
	requires(std::constructible_from<_Pointee, _Args...> && std::is_object_v<_Pointee> && !std::is_array_v<_Pointee> && !constraints::is_shared_ptr_v<_Pointee> && !constraints::is_unique_ptr_v<_Pointee>)
inline constexpr not_null_ptr<std::add_pointer_t<_Pointee>> make_not_null_ptr(_Args&&... args)
{
	return not_null_ptr<std::add_pointer_t<_Pointee>>(new _Pointee(std::forward<_Args>(args)...), owning);
}

} // namespace janecekvit::memory
