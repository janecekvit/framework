#pragma once

#include "exception/exception.h"
#include "extensions/constraints.h"

#include <compare>
#include <concepts>
#include <memory>
#include <stdexcept>
#include <type_traits>

namespace janecekvit::extensions
{

/// <summary>
/// Tag type selecting the owning raw pointer constructor of not_null_ptr.
/// </summary>
struct owning_t
{
	explicit owning_t() = default;
};

/// <summary>
/// Tag: the not_null_ptr takes ownership of the raw pointer and deletes it with std::default_delete when the last copy is destroyed.
/// </summary>
inline constexpr owning_t owning{};

/// <summary>
/// Tag type selecting the non-owning raw pointer constructor of not_null_ptr.
/// </summary>
struct non_owning_t
{
	explicit non_owning_t() = default;
};

/// <summary>
/// Tag: the not_null_ptr only observes the raw pointer and never deletes it.
/// </summary>
inline constexpr non_owning_t non_owning{};

/// <summary>
/// A wrapper that ensures a pointer is never null.
/// A raw pointer is wrapped either as owning (extensions::owning or a custom deleter) or as non-owning (extensions::non_owning or nullptr).
/// The single-argument raw pointer constructor is deprecated: it takes ownership and deletes the pointer, which is undefined behavior for a pointer to a stack or otherwise owned object.
/// </summary>
/// <typeparam name="_Type">The pointer type to wrap (raw pointer or smart pointer)</typeparam>
template <constraints::pointer_type _Type>
class [[nodiscard]] not_null_ptr
{
	using deleter_type = std::conditional_t<std::is_pointer_v<_Type>, std::shared_ptr<const void>, std::monostate>;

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
			throw exception::exception("Null pointer assignment to required_ptr");
	}

	/// <summary>
	/// Deprecated: wraps a raw pointer and silently takes ownership of it. Use the extensions::owning or extensions::non_owning overload.
	/// </summary>
	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	[[deprecated("not_null_ptr(raw) deletes the pointer; pass extensions::owning, extensions::non_owning or a deleter")]] constexpr explicit not_null_ptr(_Fwd&& ptr)
		: not_null_ptr(std::forward<_Fwd>(ptr), owning)
	{
	}

	/// <summary>
	/// Wraps a raw pointer and takes ownership of it: std::default_delete is called by the last copy.
	/// </summary>
	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, owning_t)
		: not_null_ptr(std::forward<_Fwd>(ptr), std::default_delete<std::remove_pointer_t<_Type>>())
	{
	}

	/// <summary>
	/// Wraps a raw pointer and takes ownership of it: the deleter is called by the last copy.
	/// </summary>
	template <typename _Fwd, typename _Deleter>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, _Deleter deleter)
		: _pointer(std::forward<_Fwd>(ptr))
	{
		if (!_pointer)
			throw exception::exception("Null pointer assignment to required_ptr");

		_deleter = deleter_type(_pointer, std::move(deleter));
	}

	/// <summary>
	/// Wraps a raw pointer without taking ownership: the pointer is never deleted.
	/// </summary>
	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, non_owning_t)
		: not_null_ptr(std::forward<_Fwd>(ptr), nullptr)
	{
	}

	/// <summary>
	/// Wraps a raw pointer without taking ownership: the pointer is never deleted. Equivalent to extensions::non_owning.
	/// </summary>
	template <typename _Fwd>
		requires std::is_pointer_v<std::decay_t<_Fwd>> && std::convertible_to<_Fwd, _Type>
	constexpr explicit not_null_ptr(_Fwd&& ptr, std::nullptr_t)
		: _pointer(std::forward<_Fwd>(ptr))
	{
		if (!_pointer)
			throw exception::exception("Null pointer assignment to required_ptr");
	}

	constexpr not_null_ptr(const not_null_ptr& other) = default;
	constexpr not_null_ptr(not_null_ptr&& other) noexcept
		requires constraints::is_unique_ptr_v<_Type>
	= delete;

	constexpr not_null_ptr& operator=(const not_null_ptr& other) = default;
	constexpr not_null_ptr& operator=(not_null_ptr&& other) noexcept
		requires constraints::is_unique_ptr_v<_Type>
	= delete;

	not_null_ptr& operator++() = delete;
	not_null_ptr& operator--() = delete;
	not_null_ptr operator++(int) = delete;
	not_null_ptr operator--(int) = delete;
	not_null_ptr& operator+=(std::ptrdiff_t) = delete;
	not_null_ptr& operator-=(std::ptrdiff_t) = delete;
	void operator[](std::ptrdiff_t) const = delete;

public:
	friend void swap(not_null_ptr<_Type>& lhs, not_null_ptr<_Type>& rhs) noexcept
	{
		std::swap(lhs._pointer, rhs._pointer);
		std::swap(lhs._deleter, rhs._deleter);
	}

	[[nodiscard]] constexpr _Type& get() noexcept
	{
		return _pointer;
	}

	[[nodiscard]] constexpr const _Type& get() const noexcept
	{
		return _pointer;
	}

	constexpr auto operator->() const noexcept(noexcept(std::declval<_Type>().operator->()))
	{
		if constexpr (std::is_pointer_v<_Type>)
			return _pointer;
		else
			return _pointer.operator->();
	}

	[[nodiscard]] constexpr decltype(auto) operator*() const noexcept(noexcept(*std::declval<_Type>()))
	{
		return *_pointer;
	}

	constexpr operator _Type() const noexcept(noexcept(std::declval<_Type>()))
	{
		return _pointer;
	}

	constexpr bool operator==(std::nullptr_t) const noexcept
	{
		return false;
	}

	constexpr bool operator==(const not_null_ptr& other) const noexcept
	{
		return std::to_address(_pointer) == std::to_address(other._pointer);
	}

	constexpr auto operator<=>(const not_null_ptr& other) const noexcept
	{
		return std::compare_three_way{}(std::to_address(_pointer), std::to_address(other._pointer));
	}

private:
	_Type _pointer;
	deleter_type _deleter;
};

// Deduction guide
template <typename _Type>
not_null_ptr(_Type) -> not_null_ptr<_Type>;

template <typename _Type, typename _Ownership>
	requires std::is_pointer_v<_Type>
not_null_ptr(_Type, _Ownership) -> not_null_ptr<_Type>;

template <constraints::pointer_type _Type, typename _Fwd>
inline constexpr not_null_ptr<_Type> make_required(_Fwd&& ptr)
{
	return not_null_ptr<_Type>(std::forward<_Fwd>(ptr));
}

template <typename _PointerType, typename... _Args>
	requires(
				std::same_as<_PointerType, std::unique_ptr<typename std::pointer_traits<_PointerType>::element_type>> ||
				std::same_as<_PointerType, std::shared_ptr<typename std::pointer_traits<_PointerType>::element_type>>) &&
			std::constructible_from<typename std::pointer_traits<_PointerType>::element_type, _Args...>
inline constexpr not_null_ptr<_PointerType> make_not_null_ptr(_Args&&... args)
{
	using _Pointee = typename std::pointer_traits<_PointerType>::element_type;
	if constexpr (std::is_same_v<_PointerType, std::unique_ptr<_Pointee>>)
	{
		return not_null_ptr(std::make_unique<_Pointee>(std::forward<_Args>(args)...));
	}
	else if constexpr (std::is_same_v<_PointerType, std::shared_ptr<_Pointee>>)
	{
		return not_null_ptr(std::make_shared<_Pointee>(std::forward<_Args>(args)...));
	}
	else
	{
		static_assert(constraints::always_false_v<_PointerType>,
			"Unsupported smart pointer type for in-place construction");
	}
}

template <typename _Pointee, typename... _Args>
	requires(std::constructible_from<_Pointee, _Args...> && !constraints::is_shared_ptr_v<_Pointee> && !constraints::is_unique_ptr_v<_Pointee>)
inline constexpr not_null_ptr<std::add_pointer_t<_Pointee>> make_not_null_ptr(_Args&&... args)
{
	return not_null_ptr<std::add_pointer_t<_Pointee>>(new _Pointee(std::forward<_Args>(args)...), owning);
}

} // namespace janecekvit::extensions
