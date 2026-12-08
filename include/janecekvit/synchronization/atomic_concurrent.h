/*
Copyright (c) 2021 Vit Janecek. All rights reserved.

atomic_concurrent.h
Purpose:	header file contains a copy-on-write snapshot owner: readers take immutable
			snapshots without waiting for writers, writers publish a new copy of the resource

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.00 8/12/2026
*/

#pragma once
#include "janecekvit/compatibility/compiler_support.h"

#include <array>
#include <atomic>
#include <concepts>
#include <deque>
#include <exception>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <set>
#include <stack>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

/// <summary>Copy-on-write owners: readers hold immutable snapshots, writers publish a new copy of the whole resource.</summary>
namespace janecekvit::synchronization::atomic_concurrent
{
/// <summary>
/// Write policy that serializes writers with a mutex; writes through the writer() handle or update().
/// </summary>
struct single_writer
{
};

/// <summary>
/// Write policy for concurrent writers that publish by compare-and-swap and retry on conflict; writes only through update().
/// </summary>
struct optimistic
{
};

/// <summary>
/// Satisfied by the write policies of resource_owner.
/// </summary>
template <class _Policy>
concept write_policy = std::same_as<_Policy, single_writer> || std::same_as<_Policy, optimistic>;

namespace details
{
#if defined(JANECEKVIT_HAS_ATOMIC_SHARED_PTR)
template <class _Type>
class snapshot_slot
{
public:
	explicit snapshot_slot(std::shared_ptr<const _Type> initial)
		: _current(std::move(initial))
	{
	}

	[[nodiscard]] std::shared_ptr<const _Type> load() const
	{
		return _current.load();
	}

	void store(std::shared_ptr<const _Type> desired)
	{
		_current.store(std::move(desired));
	}

	[[nodiscard]] bool compare_exchange(std::shared_ptr<const _Type>& expected, std::shared_ptr<const _Type> desired)
	{
		return _current.compare_exchange_strong(expected, std::move(desired));
	}

private:
	std::atomic<std::shared_ptr<const _Type>> _current;
};
#else
template <class _Type>
class snapshot_slot
{
public:
	explicit snapshot_slot(std::shared_ptr<const _Type> initial)
		: _current(std::move(initial))
	{
	}

	[[nodiscard]] std::shared_ptr<const _Type> load() const
	{
		std::lock_guard lock(_mutex);
		return _current;
	}

	void store(std::shared_ptr<const _Type> desired)
	{
		std::lock_guard lock(_mutex);
		_current.swap(desired);
	}

	[[nodiscard]] bool compare_exchange(std::shared_ptr<const _Type>& expected, std::shared_ptr<const _Type> desired)
	{
		std::shared_ptr<const _Type> released;
		std::lock_guard lock(_mutex);
		if (_current != expected)
		{
			released = std::exchange(expected, _current);
			return false;
		}

		_current.swap(desired);
		return true;
	}

private:
	// A replaced snapshot is released through a parameter or local declared before the lock, never under it.
	mutable std::mutex _mutex;
	std::shared_ptr<const _Type> _current;
};
#endif

struct no_writer_mutex
{
};
} // namespace details

template <class _Type, write_policy _WritePolicy>
class resource_owner;

/// <summary>
/// Edits a private copy of a single_writer owner's resource and publishes it on scope exit, unless an exception unwinds the scope.
/// </summary>
template <class _Type>
class [[nodiscard]] resource_writer
{
public:
	resource_writer(const resource_writer&) = delete;
	resource_writer(resource_writer&&) = delete;
	resource_writer& operator=(const resource_writer&) = delete;
	resource_writer& operator=(resource_writer&&) = delete;

	~resource_writer()
	{
		if (std::uncaught_exceptions() == _uncaught_exceptions_on_entry)
			_slot.store(std::move(_draft));
	}

	[[nodiscard]] _Type& get() const noexcept
	{
		return *_draft;
	}

	[[nodiscard]] _Type& operator*() const noexcept
	{
		return *_draft;
	}

	[[nodiscard]] _Type* operator->() const noexcept
	{
		return _draft.get();
	}

private:
	template <class _Owned, write_policy _Policy>
	friend class resource_owner;

	resource_writer(std::mutex& writer_mutex, details::snapshot_slot<_Type>& slot)
		: _lock(writer_mutex)
		, _slot(slot)
		, _draft(std::make_shared<_Type>(*slot.load()))
	{
	}

	std::lock_guard<std::mutex> _lock;
	details::snapshot_slot<_Type>& _slot;
	std::shared_ptr<_Type> _draft;
	int _uncaught_exceptions_on_entry = std::uncaught_exceptions();
};

/// <summary>
/// Owns a resource as an immutable snapshot: read() never waits for a writer, and every write publishes a new copy of the whole resource.
/// </summary>
template <class _Type, write_policy _WritePolicy = single_writer>
class resource_owner
{
public:
	using value_type = _Type;
	using snapshot_type = std::shared_ptr<const _Type>;
	using policy_type = _WritePolicy;

	resource_owner()
		requires std::default_initializable<_Type>
		: _slot(std::make_shared<_Type>())
	{
	}

	explicit resource_owner(_Type value)
		: _slot(std::make_shared<_Type>(std::move(value)))
	{
	}

	template <class... _Args>
		requires std::constructible_from<_Type, _Args...>
	explicit resource_owner(std::in_place_t, _Args&&... args)
		: _slot(std::make_shared<_Type>(std::forward<_Args>(args)...))
	{
	}

	resource_owner(const resource_owner&) = delete;
	resource_owner(resource_owner&&) = delete;
	resource_owner& operator=(const resource_owner&) = delete;
	resource_owner& operator=(resource_owner&&) = delete;
	~resource_owner() = default;

	/// <summary>
	/// Returns the current snapshot, which stays unchanged for as long as it is held. Waits only for the short critical section
	/// around the reference count and pointer swap: std::atomic of std::shared_ptr is not lock-free on MSVC, libstdc++ or libc++.
	/// </summary>
	[[nodiscard]] snapshot_type read() const
	{
		return _slot.load();
	}

	/// <summary>
	/// Opens a handle on a private copy that is published when the handle leaves its scope without an exception.
	/// Holds the writer lock until then: another writer() or update() on this owner from the same thread deadlocks.
	/// </summary>
	[[nodiscard]] resource_writer<_Type> writer()
		requires std::same_as<_WritePolicy, single_writer> && std::copy_constructible<_Type>
	{
		return resource_writer<_Type>(_writer_mutex, _slot);
	}

	/// <summary>
	/// Applies the callable to a copy of the current resource and publishes the copy; nothing is published if it throws.
	/// With optimistic the callable runs again on a fresh copy after a conflicting write, so it must have no side effects.
	/// </summary>
	/// <returns>The snapshot this call published.</returns>
	template <class _Callable>
		requires std::invocable<_Callable&, _Type&> && std::copy_constructible<_Type>
	snapshot_type update(_Callable&& callable)
	{
		if constexpr (std::same_as<_WritePolicy, single_writer>)
		{
			std::lock_guard lock(_writer_mutex);
			auto draft = std::make_shared<_Type>(*_slot.load());
			std::invoke(callable, *draft);
			snapshot_type published = std::move(draft);
			_slot.store(published);
			return published;
		}
		else
		{
			auto expected = _slot.load();
			while (true)
			{
				auto draft = std::make_shared<_Type>(*expected);
				std::invoke(callable, *draft);
				snapshot_type published = std::move(draft);
				if (_slot.compare_exchange(expected, published))
					return published;
			}
		}
	}

private:
	using writer_mutex_type = std::conditional_t<std::same_as<_WritePolicy, single_writer>, std::mutex, details::no_writer_mutex>;

	details::snapshot_slot<_Type> _slot;
	JANECEKVIT_NO_UNIQUE_ADDRESS writer_mutex_type _writer_mutex;
};

template <class... _Args>
using list = resource_owner<std::list<_Args...>>;

template <class... _Args>
using deque = resource_owner<std::deque<_Args...>>;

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
