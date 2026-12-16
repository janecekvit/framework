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
/// Wraps a value, or a getter and setter pair, with C#-like get and set access. An owner type passed as _SetterAccess
/// or _GetterAccess instead of public_access makes set or get, assignment from another property included, private to that owner.
/// </summary>
template <class _Resource, class _SetterAccess = public_access, class _GetterAccess = public_access>
class property
{
	friend _GetterAccess;
	friend _SetterAccess;

public:
	using getter = std::function<const _Resource&()>;
	using setter = std::function<void(const _Resource&)>;
	using const_resource = const _Resource&;

	constexpr property() = default;
	property(const property&) = default;
	virtual ~property() = default;

	property& operator=(const property&)
		requires public_access_v<_SetterAccess>
	= default;

private: // private setter
	property& operator=(const property&)
		requires(!public_access_v<_SetterAccess>)
	= default;

public: // public setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	constexpr property(_FwdResource&& resource)
		: _resource(std::forward<_FwdResource>(resource))
	{
	}

private: // private setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	constexpr property(_FwdResource&& resource)
		: _resource(std::forward<_FwdResource>(resource))
	{
	}

public: // public setter
	template <
		class _GetterFwd = getter,
		class _SetterFwd = setter,
		class _Access = _SetterAccess,
		std::enable_if_t<public_access_v<_Access> && std::is_same_v<std::invoke_result_t<std::decay_t<_GetterFwd>>, const_resource> && std::is_invocable_r_v<void, _SetterFwd, const _Resource&>, int> = 0>
	constexpr property(_GetterFwd&& get, _SetterFwd&& set)
		: _getter(std::forward<_GetterFwd>(get))
		, _setter(std::forward<_SetterFwd>(set))
	{
	}

private: // private setter
	template <
		class _GetterFwd = getter,
		class _SetterFwd = setter,
		class _Access = _SetterAccess,
		std::enable_if_t<!public_access_v<_Access> && std::is_same_v<std::invoke_result_t<std::decay_t<_GetterFwd>>, const_resource> && std::is_invocable_r_v<void, _SetterFwd, const _Resource&>, int> = 0>
	constexpr property(_GetterFwd&& get, _SetterFwd&& set)
		: _getter(std::forward<_GetterFwd>(get))
		, _setter(std::forward<_SetterFwd>(set))
	{
	}

public: // public setter
	template <class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	property(property&& other)
		: _resource(std::forward<_Resource>(other._resource))
		, _getter(std::forward<getter>(other._getter))
		, _setter(std::forward<setter>(other._setter))
	{
	}

private: // private setter
	template <class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	property(property&& other)
		: _resource(std::forward<_Resource>(other._resource))
		, _getter(std::forward<getter>(other._getter))
		, _setter(std::forward<setter>(other._setter))
	{
	}

public: // public setter
	template <class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	property& operator=(property&& other)
	{
		_resource = std::move(other._resource);
		_getter = std::move(other._getter);
		_setter = std::move(other._setter);
		return *this;
	}

private: // private setter
	template <class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	property& operator=(property&& other)
	{
		_resource = std::move(other._resource);
		_getter = std::move(other._getter);
		_setter = std::move(other._setter);
		return *this;
	}

public: // public setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && std::is_convertible_v<std::decay_t<_FwdResource>, _Resource> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	property& operator=(_FwdResource&& value)
	{
		_set(std::forward<_FwdResource>(value));
		return *this;
	}

private: // private setter
	template <class _FwdResource = _Resource, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access> && std::is_convertible_v<std::decay_t<_FwdResource>, _Resource> && !std::is_same_v<std::remove_cvref_t<_FwdResource>, property>, int> = 0>
	property& operator=(_FwdResource&& value)
	{
		_set(std::forward<_FwdResource>(value));
		return *this;
	}

private:
	template <class _FwdResource = _Resource>
	constexpr void _set(_FwdResource&& resource)
	{
		if constexpr (std::is_same_v<std::remove_cvref_t<_FwdResource>, setter>)
			_setter = std::forward<_FwdResource>(resource);
		else if (_setter)
			_setter(std::forward<_FwdResource>(resource));
		else
			_resource = std::forward<_FwdResource>(resource);
	}

	constexpr const _Resource& _get() const
	{
		if (_getter)
			return _getter();

		return _resource;
	}

public: // public setter
	template <class _Input, class _Access = _SetterAccess, std::enable_if_t<public_access_v<_Access> && (std::is_same_v<std::remove_cvref_t<_Input>, _Resource> || std::is_same_v<std::remove_cvref_t<_Input>, setter>), int> = 0>
	constexpr void set(_Input&& value)
	{
		_set(std::forward<_Input>(value));
	}

private: // private setter
	template <class _Input, class _Access = _SetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	constexpr void set(_Input&& value)
	{
		_set(std::forward<_Input>(value));
	}

public: // public getter
	template <class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr operator const _Resource&() const&
	{
		return _get();
	}

private: // private getter
	template <class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr operator const _Resource&() const&
	{
		return _get();
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr operator _Resource&() &
	{
		return const_cast<_Resource&>(_get());
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr operator _Resource&() &
	{
		return const_cast<_Resource&>(_get());
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr operator _Resource&&() &&
	{
		return std::move(const_cast<_Resource&&>(_get()));
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr operator _Resource&&() &&
	{
		return std::move(const_cast<_Resource&&>(_get()));
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_convertible_v<_Quantified, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() const
	{
		return static_cast<bool>(_get());
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_convertible_v<_Quantified, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() const
	{
		return static_cast<bool>(_get());
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _get().begin();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _get().begin();
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _get().end();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _get().end();
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _get().size();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access> && constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _get().size();
	}

private:
	template <bool _IsPointer>
	[[nodiscard]] constexpr auto _get_pointer() const -> std::conditional_t<_IsPointer, const _Resource&, const _Resource*>
	{
		if constexpr (_IsPointer)
		{
			return _get();
		}
		else
		{
			return std::addressof(_get());
		}
	}

public: // public setter and getter
	template <class _Quantified = _Resource, class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr auto operator->() &
	{
		constexpr auto is_pointer = std::is_pointer_v<_Quantified>;
		return const_cast<std::conditional_t<is_pointer, _Resource&, _Resource*>>(_get_pointer<is_pointer>());
	}

private: // private setter or getter
	template <class _Quantified = _Resource, class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr auto operator->() &
	{
		constexpr auto is_pointer = std::is_pointer_v<_Quantified>;
		return const_cast<std::conditional_t<is_pointer, _Resource&, _Resource*>>(_get_pointer<is_pointer>());
	}

public: // public getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const&
	{
		return _get_pointer<std::is_pointer_v<_Quantified>>();
	}

private: // private getter
	template <class _Quantified = _Resource, class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const&
	{
		return _get_pointer<std::is_pointer_v<_Quantified>>();
	}

public: // public getter
	template <class _Access = _GetterAccess, std::enable_if_t<public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr const _Resource* operator&() const&
	{
		return std::addressof(_get());
	}

private: // private getter
	template <class _Access = _GetterAccess, std::enable_if_t<!public_access_v<_Access>, int> = 0>
	[[nodiscard]] constexpr const _Resource* operator&() const&
	{
		return std::addressof(_get());
	}

public: // public setter and getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<public_access_v<_Access> && public_access_v<_ReadAccess>, int> = 0>
	[[nodiscard]] constexpr _Resource* operator&() &
	{
		return std::addressof(const_cast<_Resource&>(_get()));
	}

private: // private setter or getter
	template <class _Access = _SetterAccess, class _ReadAccess = _GetterAccess, std::enable_if_t<!(public_access_v<_Access> && public_access_v<_ReadAccess>), int> = 0>
	[[nodiscard]] constexpr _Resource* operator&() &
	{
		return std::addressof(const_cast<_Resource&>(_get()));
	}

private:
	_Resource _resource = {};
	getter _getter;
	setter _setter;
};

} // namespace janecekvit::utility
