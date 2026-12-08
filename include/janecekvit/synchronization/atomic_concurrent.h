/*
Copyright (c) 2021 Vit Janecek. All rights reserved.

atomic_concurrent.h
Purpose:	header file contains set of atomic thread-safe concurrent containers,
			also methods that implemented over basic stl containers and
			thread-safe methods for every possible concurrent object

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 0.81 31/12/2021
*/

#pragma once
#include "janecekvit/constraints/constraints.h"

#include <array>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <exception>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <stack>
#include <stop_token>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(__experimental)

namespace janecekvit::synchronization::atomic_concurrent
{
template <class _Type>
class resource_owner;

/// <summary>
/// Writes a private copy of the owner's resource and publishes it when the writer is destroyed.
/// </summary>
template <class _Type>
class resource_writer
{
public:
	constexpr resource_writer(resource_owner<_Type>* owner, std::source_location&& location) noexcept
		: _owner(owner)
		, _location(std::move(location))
	{
		const auto current_resource = _owner->_get_value();
		_resource = std::make_shared<_Type>(*current_resource);
	}

	constexpr resource_writer(const resource_writer&) noexcept = delete;

	constexpr resource_writer(resource_writer&& other) noexcept
		: _resource(std::move(other._resource))
		, _owner(other._owner)
		, _location(other._location)
	{
	}

	virtual ~resource_writer()
	{
		if (_resource && _owner)
			_owner->_update_value(std::move(_resource));
	}

	constexpr resource_writer& operator=(const resource_writer&) noexcept = delete;

	constexpr resource_writer& operator=(resource_writer&& other) noexcept
	{
		_resource = std::move(other._resource);
		_owner = other._owner;
		_location = other._location;
		return *this;
	}

	[[nodiscard]] constexpr operator _Type&() const
	{
		return *_resource;
	}

	[[nodiscard]] constexpr const std::shared_ptr<_Type> operator->() const
	{
		return _resource;
	}

	[[nodiscard]] constexpr _Type& get() const
	{
		return *_resource;
	}

	template <class _FwdType>
		requires std::is_constructible_v<_Type, _FwdType> || std::is_same_v<_Type, _FwdType>
	constexpr void set(_FwdType&& object)
	{
		_resource = std::make_shared<_FwdType>(std::forward<_FwdType>(object));
	}

	constexpr void swap(_Type& object) noexcept
	{
		std::swap(*_resource, object);
	}

	[[nodiscard]] constexpr _Type move()
	{
		return std::move(*_resource);
	}

	[[nodiscard]] constexpr _Type& operator()() const
	{
		return *_resource;
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _resource->begin();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _resource->end();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _resource->size();
	}

	template <class _Key>
	[[nodiscard]] constexpr auto& operator[](const _Key& key)
	{
		return (*_resource)[key];
	}

	template <class _Key>
	[[nodiscard]] constexpr const auto& operator[](const _Key& key) const
	{
		return (*_resource)[key];
	}

private:
	std::shared_ptr<_Type> _resource;
	resource_owner<_Type>* _owner = nullptr;
	std::source_location _location;
};

/// <summary>
/// Reads the snapshot of the owner's resource taken when the reader was created.
/// </summary>
template <class _Type>
class resource_reader
{
public:
	constexpr resource_reader(const resource_owner<_Type>* owner, std::source_location&& location) noexcept
		: _resource(owner->_get_value())
		, _owner(owner)
		, _location(std::move(location))
	{
	}

	constexpr resource_reader(const resource_reader&) noexcept = delete;

	constexpr resource_reader(resource_reader&& other) noexcept
		: _resource(std::move(other._resource))
		, _owner(other._owner)
		, _location(other._location)
	{
	}

	virtual ~resource_reader() = default;

	constexpr resource_reader& operator=(const resource_reader&) noexcept = delete;

	constexpr resource_reader& operator=(resource_reader&& other) noexcept
	{
		_resource = std::move(other._resource);
		_owner = other._owner;
		_location = other._location;
		return *this;
	}

	[[nodiscard]] constexpr operator const _Type&() const
	{
		return *_resource;
	}

	[[nodiscard]] constexpr const std::shared_ptr<const _Type> operator->() const
	{
		return _resource;
	}

	[[nodiscard]] constexpr const _Type& get() const
	{
		return *_resource;
	}

	[[nodiscard]] constexpr const _Type& operator()() const
	{
		return *_resource;
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const
	{
		return _resource->begin();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const
	{
		return _resource->end();
	}

	template <class _Quantified = _Type, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const
	{
		return _resource->size();
	}

	template <class _Key>
	[[nodiscard]] constexpr const auto& operator[](const _Key& key) const
	{
		return (*_resource)[key];
	}

private:
	std::shared_ptr<const _Type> _resource;
	const resource_owner<_Type>* _owner = nullptr;
	std::source_location _location;
};

/// <summary>
/// Owns a resource as an atomic shared_ptr: readers take snapshots, one writer at a time publishes a new copy.
/// </summary>
template <class _Type>
class resource_owner
{
	friend class resource_writer<_Type>;
	friend class resource_reader<_Type>;

public:
	constexpr resource_owner() = default;

	template <class _FwdType>
		requires std::is_constructible_v<_Type, _FwdType> || std::is_same_v<_Type, _FwdType>
	constexpr resource_owner(_FwdType&& object) noexcept
		: _resource(std::make_shared<_FwdType>(std::forward<_FwdType>(object)))
	{
	}

	constexpr resource_owner<_Type>& operator=(resource_owner<_Type>&& other) noexcept
	{
		_resource = std::move(other._resource.load());
		return *this;
	}

	virtual ~resource_owner()
	{
		_stop_source.request_stop();
	}

	[[nodiscard]] constexpr resource_writer<_Type> writer(std::source_location location = std::source_location::current())
	{
		std::unique_lock lock(_writer_mutex);
		_writer_signal.wait(lock, _stop_source.get_token(), [&]()
			{
				return !_writer_acquired || _stop_source.stop_requested();
			});

		if (_stop_source.stop_requested())
			throw std::exception("Break all waiting threads due container destruction.");

		_writer_acquired = true;
		return resource_writer<_Type>(this, std::move(location));
	}

	[[nodiscard]] constexpr std::optional<resource_writer<_Type>> try_to_acquire_writer(std::source_location location = std::source_location::current()) noexcept
	{
		if (_writer_acquired)
			return {};

		std::unique_lock lock(_writer_mutex);
		if (_writer_acquired)
			return {};

		_writer_acquired = true;
		return resource_writer<_Type>(this, std::move(location));
	}

	[[nodiscard]] constexpr resource_reader<_Type> reader(std::source_location location = std::source_location::current()) const noexcept
	{
		return resource_reader<_Type>(this, std::move(location));
	}

	constexpr bool is_writer_free() const
	{
		return !_writer_acquired;
	}

private:
	constexpr decltype(auto) _get_value() const
	{
		return _resource.load();
	}

	constexpr void _update_value(std::shared_ptr<_Type>&& value)
	{
		_resource.store(std::move(value));
		_writer_acquired = false;
		_writer_signal.notify_one();
	}

	mutable std::atomic<std::shared_ptr<_Type>> _resource = std::make_shared<_Type>();
	std::atomic<bool> _writer_acquired = false;

	std::mutex _writer_mutex;
	std::stop_source _stop_source;
	std::condition_variable_any _writer_signal;
};

template <class... _Args>
using list = resource_owner<std::list<_Args...>>;

template <class... _Args>
using queue = resource_owner<std::queue<_Args...>>;

template <class... _Args>
using stack = resource_owner<std::stack<_Args...>>;

template <class... _Args>
using array = resource_owner<std::array<_Args...>>;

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

} // namespace janecekvit::synchronization::atomic_concurrent
#endif
