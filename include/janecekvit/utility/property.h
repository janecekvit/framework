#pragma once

/*
Copyright (c) 2020 Vit Janecek. All rights reserved.

property.h
Purpose:	header file contains Getter/Setter mechanism

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.09 01/06/2020
*/

#include "janecekvit/constraints/constraints.h"

#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace janecekvit::utility
{
/// <summary>
/// Access tag that leaves get or set of a property public.
/// </summary>
class public_access
{
};

template <class _Access>
inline constexpr bool public_access_v = std::is_same_v<_Access, public_access>;

/// <summary>
/// Wraps a value with C#-like get and set access. An owner type passed as _SetterAccess or _GetterAccess instead of
/// public_access makes set or get, assignment from another property included, private to that owner.
/// </summary>
template <class _Resource, class _SetterAccess = public_access, class _GetterAccess = public_access>
class property
{
	friend _GetterAccess;
	friend _SetterAccess;

public:
	using const_resource = const _Resource&;

	constexpr property()
		requires std::is_default_constructible_v<_Resource>
	= default;

	property(const property&) = default;
	~property() = default;

	property& operator=(const property&)
		requires(public_access_v<_SetterAccess> && std::is_copy_assignable_v<_Resource>)
	= default;

private: // private setter
	property& operator=(const property&)
		requires(!public_access_v<_SetterAccess> && std::is_copy_assignable_v<_Resource>)
	= default;

public: // public setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property> && std::is_constructible_v<_Resource, _FwdResource>, int> = 0>
	constexpr explicit(!std::is_convertible_v<_FwdResource, _Resource>) property(_FwdResource&& resource)
		: _resource(std::forward<_FwdResource>(resource))
	{
	}

private: // private setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property> && std::is_constructible_v<_Resource, _FwdResource>, int> = 0>
	constexpr explicit(!std::is_convertible_v<_FwdResource, _Resource>) property(_FwdResource&& resource)
		: _resource(std::forward<_FwdResource>(resource))
	{
	}

public: // public setter
	template <class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_move_constructible_v<_Resource>, int> = 0>
	property(property&& other) noexcept(std::is_nothrow_move_constructible_v<_Resource>)
		: _resource(std::forward<_Resource>(other._resource))
	{
	}

private: // private setter
	template <class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && std::is_move_constructible_v<_Resource>, int> = 0>
	property(property&& other) noexcept(std::is_nothrow_move_constructible_v<_Resource>)
		: _resource(std::forward<_Resource>(other._resource))
	{
	}

public: // public setter
	template <class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_move_assignable_v<_Resource>, int> = 0>
	property& operator=(property&& other) noexcept(std::is_nothrow_move_assignable_v<_Resource>)
	{
		_resource = std::move(other._resource);
		return *this;
	}

private: // private setter
	template <class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && std::is_move_assignable_v<_Resource>, int> = 0>
	property& operator=(property&& other) noexcept(std::is_nothrow_move_assignable_v<_Resource>)
	{
		_resource = std::move(other._resource);
		return *this;
	}

public: // public setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_convertible_v<_FwdResource, _Resource> && std::is_assignable_v<_Resource&, _FwdResource> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	property& operator=(_FwdResource&& value)
	{
		_resource = std::forward<_FwdResource>(value);
		return *this;
	}

private: // private setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && std::is_convertible_v<_FwdResource, _Resource> && std::is_assignable_v<_Resource&, _FwdResource> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	property& operator=(_FwdResource&& value)
	{
		_resource = std::forward<_FwdResource>(value);
		return *this;
	}

public: // public setter
	template <class _Input, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_same_v<std::remove_cvref_t<_Input>, _Resource>, int> = 0>
	constexpr void set(_Input&& value)
	{
		_resource = std::forward<_Input>(value);
	}

private: // private setter
	template <class _Input, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	constexpr void set(_Input&& value)
	{
		_resource = std::forward<_Input>(value);
	}

public: // public getter
	template <class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr operator const _Resource&() const&
	{
		return _resource;
	}

private: // private getter
	template <class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr operator const _Resource&() const&
	{
		return _resource;
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr operator _Resource&() &
	{
		return _resource;
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr operator _Resource&() &
	{
		return _resource;
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr operator _Resource&&() &&
	{
		return std::move(_resource);
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr operator _Resource&&() &&
	{
		return std::move(_resource);
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_constructible_v<bool, const _Quantified&> && !std::is_same_v<std::remove_cv_t<_Quantified>, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() const
	{
		return static_cast<bool>(_resource);
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && std::is_constructible_v<bool, const _Quantified&> && !std::is_same_v<std::remove_cv_t<_Quantified>, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() const
	{
		return static_cast<bool>(_resource);
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _resource.begin();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _resource.begin();
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _resource.end();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _resource.end();
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _resource.size();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _resource.size();
	}

public: // public setter and getter
	template <class _Quantified = _Resource, class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr auto operator->() & -> std::conditional_t<std::is_pointer_v<_Quantified>, _Resource&, _Resource*>
	{
		return _get_pointer(_resource);
	}

private: // private setter or getter
	template <class _Quantified = _Resource, class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr auto operator->() & -> std::conditional_t<std::is_pointer_v<_Quantified>, _Resource&, _Resource*>
	{
		return _get_pointer(_resource);
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const& -> std::conditional_t<std::is_pointer_v<_Quantified>, const _Resource&, const _Resource*>
	{
		return _get_pointer(_resource);
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const& -> std::conditional_t<std::is_pointer_v<_Quantified>, const _Resource&, const _Resource*>
	{
		return _get_pointer(_resource);
	}

public: // public getter
	template <class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr const _Resource* operator&() const&
	{
		return std::addressof(_resource);
	}

private: // private getter
	template <class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr const _Resource* operator&() const&
	{
		return std::addressof(_resource);
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr _Resource* operator&() &
	{
		return std::addressof(_resource);
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr _Resource* operator&() &
	{
		return std::addressof(_resource);
	}

private:
	template <class _Value>
		requires std::same_as<std::remove_const_t<_Value>, std::remove_const_t<_Resource>>
	[[nodiscard]] static constexpr auto _get_pointer(_Value& value) noexcept -> std::conditional_t<std::is_pointer_v<_Resource>, _Value&, _Value*>
	{
		if constexpr (std::is_pointer_v<_Resource>)
			return value;
		else
			return std::addressof(value);
	}

	_Resource _resource{};
};

/// <summary>
/// A value kept elsewhere and reached only through a getter and a setter: every read calls the getter, every write the setter.
/// Access follows _SetterAccess and _GetterAccess like property. It is not copied or moved; assignment from another one writes its value.
/// </summary>
template <class _Resource, class _SetterAccess = public_access, class _GetterAccess = public_access>
class accessor_property
{
	friend _GetterAccess;
	friend _SetterAccess;

public:
	/// <summary>
	/// Keeps the value returned by the getter alive for the member access of operator->.
	/// </summary>
	class arrow_proxy
	{
	public:
		constexpr explicit arrow_proxy(_Resource&& value)
			: _value(std::move(value))
		{
		}

		[[nodiscard]] constexpr const _Resource* operator->() const noexcept
		{
			return std::addressof(_value);
		}

	private:
		_Resource _value;
	};

	using getter = std::function<_Resource()>;
	using setter = std::function<void(const _Resource&)>;

	accessor_property(const accessor_property&) = delete;
	accessor_property(accessor_property&&) = delete;
	~accessor_property() = default;

public: // public setter
	template <class _Getter, class _Setter>
		requires public_access_v<_SetterAccess> && std::constructible_from<getter, _Getter> && std::constructible_from<setter, _Setter>
	accessor_property(_Getter&& read, _Setter&& write)
		: _getter(std::forward<_Getter>(read))
		, _setter(std::forward<_Setter>(write))
	{
	}

private: // private setter
	template <class _Getter, class _Setter>
		requires(!public_access_v<_SetterAccess>) && std::constructible_from<getter, _Getter> && std::constructible_from<setter, _Setter>
	accessor_property(_Getter&& read, _Setter&& write)
		: _getter(std::forward<_Getter>(read))
		, _setter(std::forward<_Setter>(write))
	{
	}

public: // public setter
	accessor_property& operator=(const accessor_property& other)
		requires public_access_v<_SetterAccess>
	{
		_setter(other._getter());
		return *this;
	}

private: // private setter
	accessor_property& operator=(const accessor_property& other)
		requires(!public_access_v<_SetterAccess>)
	{
		_setter(other._getter());
		return *this;
	}

public: // public setter
	accessor_property& operator=(accessor_property&& other)
		requires public_access_v<_SetterAccess>
	{
		_setter(other._getter());
		return *this;
	}

private: // private setter
	accessor_property& operator=(accessor_property&& other)
		requires(!public_access_v<_SetterAccess>)
	{
		_setter(other._getter());
		return *this;
	}

public: // public setter
	template <class _Value>
		requires public_access_v<_SetterAccess> && std::convertible_to<_Value, _Resource> && (!std::same_as<std::remove_cvref_t<_Value>, accessor_property>)
	accessor_property& operator=(_Value&& value)
	{
		_setter(std::forward<_Value>(value));
		return *this;
	}

private: // private setter
	template <class _Value>
		requires(!public_access_v<_SetterAccess>) && std::convertible_to<_Value, _Resource> && (!std::same_as<std::remove_cvref_t<_Value>, accessor_property>)
	accessor_property& operator=(_Value&& value)
	{
		_setter(std::forward<_Value>(value));
		return *this;
	}

public: // public setter
	template <class _Value>
		requires public_access_v<_SetterAccess> && std::convertible_to<_Value, _Resource>
	void set(_Value&& value)
	{
		_setter(std::forward<_Value>(value));
	}

private: // private setter
	template <class _Value>
		requires(!public_access_v<_SetterAccess>) && std::convertible_to<_Value, _Resource>
	void set(_Value&& value)
	{
		_setter(std::forward<_Value>(value));
	}

public: // public getter
	[[nodiscard]] operator _Resource() const
		requires public_access_v<_GetterAccess>
	{
		return _getter();
	}

private: // private getter
	[[nodiscard]] operator _Resource() const
		requires(!public_access_v<_GetterAccess>)
	{
		return _getter();
	}

public: // public getter
	[[nodiscard]] explicit operator bool() const
		requires public_access_v<_GetterAccess> && (constraints::is_convertible_v<_Resource, bool> || constraints::is_explicitly_convertible_v<_Resource, bool>)
	{
		return static_cast<bool>(_getter());
	}

private: // private getter
	[[nodiscard]] explicit operator bool() const
		requires(!public_access_v<_GetterAccess>) && (constraints::is_convertible_v<_Resource, bool> || constraints::is_explicitly_convertible_v<_Resource, bool>)
	{
		return static_cast<bool>(_getter());
	}

public: // public getter
	[[nodiscard]] auto operator->() const
		requires public_access_v<_GetterAccess>
	{
		return _get_pointer();
	}

private: // private getter
	[[nodiscard]] auto operator->() const
		requires(!public_access_v<_GetterAccess>)
	{
		return _get_pointer();
	}

private:
	[[nodiscard]] auto _get_pointer() const
	{
		if constexpr (std::is_pointer_v<_Resource>)
			return _getter();
		else
			return arrow_proxy(_getter());
	}

	getter _getter;
	setter _setter;
};

} // namespace janecekvit::utility
