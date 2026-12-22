/*
Copyright (c) 2021 Vit Janecek. All rights reserved.

concurrent.h
Purpose:	header file contains set of thread-safe concurrent containers,
			also methods that implemented over basic stl containers and
			thread-safe methods for every possible concurrent object.
			A copy of a resource owner is shallow: it shares the resource
			and its mutex with the original.

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 2.04 9/1/2022
*/

#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/lock_owner.h"
#include "janecekvit/synchronization/signal.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <stack>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

/// <summary>Thread-safe owners of a resource guarded by a shared mutex, and aliases for the standard containers.</summary>
namespace janecekvit::synchronization::concurrent
{
template <class _Type, lock_tracking_policy _Policy = lock_tracking_disabled>
class resource_owner_base;

namespace details
{
template <class _Resource, class _Key>
concept indexable = requires(_Resource& resource, const _Key& key) { resource[key]; };

template <class _Resource, class _Key>
concept gives_value_by_index = requires(_Resource& resource, const _Key& key) { { resource[key] } -> std::same_as<typename _Resource::value_type>; };
} // namespace details

/// <summary>
/// Exclusive (read-write) access to the resource of a resource_owner_base for the lifetime of the holder.
/// </summary>
template <class _Type, lock_tracking_policy _Policy>
class [[nodiscard]] exclusive_resource_holder : public exclusive_lock_holder<std::shared_mutex, _Policy>
{
	using base_type = exclusive_lock_holder<std::shared_mutex, _Policy>;

public:
	constexpr exclusive_resource_holder(resource_owner_base<_Type, _Policy>& owner)
		: base_type(owner)
		, _resource(owner._resource.get())
	{
	}

	constexpr exclusive_resource_holder(resource_owner_base<_Type, _Policy>& owner, std::source_location&& location)
		: base_type(owner, std::move(location), typeid(_Type))
		, _resource(owner._resource.get())
	{
	}

	virtual ~exclusive_resource_holder() = default;

	constexpr exclusive_resource_holder(const exclusive_resource_holder&) noexcept = delete;

	constexpr exclusive_resource_holder(exclusive_resource_holder&& other) noexcept
		: base_type(std::move(other))
		, _resource(other._resource)
	{
	}

	constexpr exclusive_resource_holder& operator=(const exclusive_resource_holder&) noexcept = delete;

	constexpr exclusive_resource_holder& operator=(exclusive_resource_holder&& other) noexcept
	{
		base_type::operator=(std::move(other));
		_resource = other._resource;
		return *this;
	}

	[[nodiscard]] constexpr operator _Type&() const JANECEKVIT_LIFETIMEBOUND
	{
		return get();
	}

	[[nodiscard]] constexpr _Type* operator->() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource;
	}

	[[nodiscard]] constexpr _Type& get() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return *_resource;
	}

	template <class _FwdType>
		requires std::constructible_from<_Type, _FwdType> && std::is_move_assignable_v<_Type>
	constexpr void set(_FwdType&& object) const
	{
		this->_check_ownership();
		*_resource = _Type(std::forward<_FwdType>(object));
	}

	constexpr void swap(_Type& object) const
	{
		this->_check_ownership();
		std::swap(object, *_resource);
	}

	[[nodiscard]] constexpr _Type move() const
	{
		this->_check_ownership();
		return std::move(*_resource);
	}

	[[nodiscard]] constexpr _Type& operator()() const JANECEKVIT_LIFETIMEBOUND
	{
		return get();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource->begin();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource->end();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		this->_check_ownership();
		return _resource->size();
	}

	template <class _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key) JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return (*_resource)[key];
	}

	template <class _Key>
		requires details::gives_value_by_index<_Type, _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key)
	{
		this->_check_ownership();
		return (*_resource)[key];
	}

	template <class _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key) const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		if constexpr (details::indexable<const _Type, _Key>)
			return std::as_const(*_resource)[key];
		else
			return std::as_const((*_resource)[key]);
	}

	template <class _Key>
		requires details::gives_value_by_index<const _Type, _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key) const
	{
		this->_check_ownership();
		return std::as_const(*_resource)[key];
	}

private:
	_Type* _resource;
};

/// <summary>
/// Shared (read-only) access to the resource of a resource_owner_base for the lifetime of the holder.
/// </summary>
template <class _Type, lock_tracking_policy _Policy>
class [[nodiscard]] concurrent_resource_holder : public concurrent_lock_holder<std::shared_mutex, _Policy>
{
	using base_type = concurrent_lock_holder<std::shared_mutex, _Policy>;

public:
	constexpr concurrent_resource_holder(resource_owner_base<_Type, _Policy>& owner)
		: base_type(owner)
		, _resource(owner._resource.get())
	{
	}

	constexpr concurrent_resource_holder(resource_owner_base<_Type, _Policy>& owner, std::source_location&& location)
		: base_type(owner, std::move(location), typeid(_Type))
		, _resource(owner._resource.get())
	{
	}

	~concurrent_resource_holder() = default;

	constexpr concurrent_resource_holder(const concurrent_resource_holder&) noexcept = delete;

	constexpr concurrent_resource_holder(concurrent_resource_holder&& other) noexcept
		: base_type(std::move(other))
		, _resource(other._resource)
	{
	}

	constexpr concurrent_resource_holder& operator=(const concurrent_resource_holder&) noexcept = delete;

	constexpr concurrent_resource_holder& operator=(concurrent_resource_holder&& other) noexcept
	{
		base_type::operator=(std::move(other));
		_resource = other._resource;
		return *this;
	}

	[[nodiscard]] constexpr operator const _Type&() const JANECEKVIT_LIFETIMEBOUND
	{
		return get();
	}

	[[nodiscard]] constexpr const _Type* operator->() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource;
	}

	[[nodiscard]] constexpr const _Type& get() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return *_resource;
	}

	[[nodiscard]] constexpr const _Type& operator()() const JANECEKVIT_LIFETIMEBOUND
	{
		return get();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource->begin();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return _resource->end();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		this->_check_ownership();
		return _resource->size();
	}

	template <class _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key) const JANECEKVIT_LIFETIMEBOUND
	{
		this->_check_ownership();
		return (*_resource)[key];
	}

	template <class _Key>
		requires details::gives_value_by_index<const _Type, _Key>
	[[nodiscard]] constexpr decltype(auto) operator[](const _Key& key) const
	{
		this->_check_ownership();
		return (*_resource)[key];
	}

private:
	const _Type* _resource;
};

/// <summary>
/// Owns a resource and hands out exclusive() and concurrent() holders that lock it for their lifetime.
/// </summary>
template <class _Type, lock_tracking_policy _Policy>
class [[nodiscard]] resource_owner_base : public lock_owner_base<std::shared_mutex, _Policy>
{
	friend exclusive_resource_holder<_Type, _Policy>;
	friend concurrent_resource_holder<_Type, _Policy>;

	using base_type = lock_owner_base<std::shared_mutex, _Policy>;

public:
	using exclusive_holder_type = exclusive_resource_holder<_Type, _Policy>;
	using concurrent_holder_type = concurrent_resource_holder<_Type, _Policy>;

public:
	constexpr resource_owner_base() = default;

	~resource_owner_base()
	{
		if constexpr (!_Policy::is_compile_time || _Policy::should_track())
		{
			if (this->_is_last_tracked_owner())
			{
				exclusive_lock_holder<std::shared_mutex, _Policy> pending_holders(*this);
			}
		}
	}

	resource_owner_base(const resource_owner_base&) = default;

	resource_owner_base(resource_owner_base&& other) noexcept
		: resource_owner_base(std::as_const(other))
	{
	}

	resource_owner_base& operator=(const resource_owner_base&) = default;

	resource_owner_base& operator=(resource_owner_base&& other) noexcept
	{
		return *this = std::as_const(other);
	}

	constexpr explicit resource_owner_base(_Type&& object)
		requires std::move_constructible<_Type>
		: base_type()
		, _resource(std::make_shared<_Type>(std::forward<_Type>(object)))
	{
	}

	template <class... _Args>
		requires std::constructible_from<_Type, _Args...>
	constexpr explicit resource_owner_base(std::in_place_t, _Args&&... arguments)
		: base_type()
		, _resource(std::make_shared<_Type>(std::forward<_Args>(arguments)...))
	{
	}

	[[nodiscard]] constexpr auto exclusive()
		requires(_Policy::is_compile_time && !_Policy::should_track())
	{
		return exclusive_resource_holder<_Type, _Policy>(*this);
	}

	[[nodiscard]] constexpr auto exclusive(std::source_location location = std::source_location::current())
		requires(_Policy::is_compile_time && _Policy::should_track())
	{
		return exclusive_resource_holder<_Type, _Policy>(*this, std::move(location));
	}

	[[nodiscard]] auto exclusive(std::source_location location = std::source_location::current())
		requires(!_Policy::is_compile_time)
	{
		if (_Policy::should_track())
		{
			return exclusive_resource_holder<_Type, _Policy>(*this, std::move(location));
		}
		return exclusive_resource_holder<_Type, _Policy>(*this);
	}

	[[nodiscard]] constexpr auto concurrent() const
		requires(_Policy::is_compile_time && !_Policy::should_track())
	{
		return concurrent_resource_holder<_Type, _Policy>(const_cast<resource_owner_base<_Type, _Policy>&>(*this));
	}

	[[nodiscard]] constexpr auto concurrent(std::source_location location = std::source_location::current()) const
		requires(_Policy::is_compile_time && _Policy::should_track())
	{
		return concurrent_resource_holder<_Type, _Policy>(const_cast<resource_owner_base<_Type, _Policy>&>(*this), std::move(location));
	}

	[[nodiscard]] auto concurrent(std::source_location location = std::source_location::current()) const
		requires(!_Policy::is_compile_time)
	{
		if (_Policy::should_track())
		{
			return concurrent_resource_holder<_Type, _Policy>(const_cast<resource_owner_base<_Type, _Policy>&>(*this), std::move(location));
		}
		return concurrent_resource_holder<_Type, _Policy>(const_cast<resource_owner_base<_Type, _Policy>&>(*this));
	}

private:
	std::shared_ptr<_Type> _resource = std::make_shared<_Type>();
};

/// <summary>Resource owner without lock tracking.</summary>
template <class _Type>
using resource_owner_release = resource_owner_base<_Type, lock_tracking_disabled>;

/// <summary>Resource owner that always tracks its locks.</summary>
template <class _Type>
using resource_owner_debug = resource_owner_base<_Type, lock_tracking_enabled>;

/// <summary>Resource owner whose lock tracking is switched on and off at run time.</summary>
template <class _Type>
using resource_owner_runtime = resource_owner_base<_Type, lock_tracking_runtime>;

#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
template <class _Type>
using resource_owner = resource_owner_runtime<_Type>;
#elif defined(NDEBUG) || defined(SYNCHRONIZATION_NO_TRACKING)
template <class _Type>
using resource_owner = resource_owner_release<_Type>;
#else
template <class _Type>
using resource_owner = resource_owner_debug<_Type>;
#endif

template <class... _Args>
using list = resource_owner<std::list<_Args...>>;

template <class... _Args>
using deque = resource_owner<std::deque<_Args...>>;

template <class... _Args>
using queue = resource_owner<std::queue<_Args...>>;

template <class... _Args>
using stack = resource_owner<std::stack<_Args...>>;

template <class _Type, std::size_t _Size>
using array = resource_owner<std::array<_Type, _Size>>;

template <class... _Args>
using vector = resource_owner<std::vector<_Args...>>;

template <class... _Args>
using set = resource_owner<std::set<_Args...>>;

template <class... _Args>
using map = resource_owner<std::map<_Args...>>;

template <class... _Args>
using multiset = resource_owner<std::multiset<_Args...>>;

template <class... _Args>
using multimap = resource_owner<std::multimap<_Args...>>;

template <class... _Args>
using unordered_set = resource_owner<std::unordered_set<_Args...>>;

template <class... _Args>
using unordered_map = resource_owner<std::unordered_map<_Args...>>;

template <class... _Args>
using unordered_multiset = resource_owner<std::unordered_multiset<_Args...>>;

template <class... _Args>
using unordered_multimap = resource_owner<std::unordered_multimap<_Args...>>;

template <class _Arg>
using functor = resource_owner<std::function<_Arg>>;

} // namespace janecekvit::synchronization::concurrent
