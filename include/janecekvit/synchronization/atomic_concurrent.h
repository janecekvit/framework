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
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <limits>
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
#include <variant>
#include <vector>

#if defined(JANECEKVIT_HAS_ATOMIC_SHARED_PTR)

/// <summary>Copy-on-write owners: readers hold immutable snapshots, writers publish a new copy of the whole resource.</summary>
namespace janecekvit::synchronization::atomic_concurrent
{
/// <summary>
/// How writers of a resource_owner publish: one at a time under a mutex, or concurrently by compare-and-swap with retry.
/// </summary>
enum class write_policy
{
	single_writer,
	optimistic,
};

template <class _Type, write_policy _WritePolicy>
class resource_owner;

/// <summary>
/// Edits a private copy of the resource and publishes it on scope exit, unless an exception unwinds the scope.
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
			_owner._publish(std::move(_draft));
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
	friend class resource_owner<_Type, write_policy::single_writer>;

	explicit resource_writer(resource_owner<_Type, write_policy::single_writer>& owner)
		: _lock(owner._writer_mutex)
		, _owner(owner)
		, _draft(std::make_shared<_Type>(*owner.read()))
	{
	}

	std::lock_guard<std::mutex> _lock;
	resource_owner<_Type, write_policy::single_writer>& _owner;
	std::shared_ptr<_Type> _draft;
	int _uncaught_exceptions_on_entry = std::uncaught_exceptions();
};

/// <summary>
/// One thread's view of a resource_owner: reloads its snapshot only after a write was published, so a read writes no shared memory.
/// </summary>
template <class _Type, write_policy _WritePolicy = write_policy::single_writer>
class cached_reader
{
public:
	cached_reader(const cached_reader&) = delete;
	cached_reader& operator=(const cached_reader&) = delete;

	cached_reader(cached_reader&& other) noexcept
		: _owner(other._owner)
		, _seen_version(std::exchange(other._seen_version, stale_version))
		, _snapshot(std::move(other._snapshot))
	{
	}

	cached_reader& operator=(cached_reader&& other) noexcept
	{
		if (this == std::addressof(other))
			return *this;

		_owner = other._owner;
		_seen_version = std::exchange(other._seen_version, stale_version);
		_snapshot = std::move(other._snapshot);
		return *this;
	}

	~cached_reader() = default;

	/// <summary>
	/// The reference stays valid until the next get(); until then the reader keeps that snapshot alive.
	/// </summary>
	[[nodiscard]] const _Type& get()
	{
		if (const std::uint64_t published_version = _owner->_version; published_version != _seen_version)
		{
			_snapshot = _owner->read();
			_seen_version = published_version;
		}

		return *_snapshot;
	}

	[[nodiscard]] const _Type& operator*()
	{
		return get();
	}

	[[nodiscard]] const _Type* operator->()
	{
		return std::addressof(get());
	}

private:
	friend class resource_owner<_Type, _WritePolicy>;

	static constexpr std::uint64_t stale_version = std::numeric_limits<std::uint64_t>::max();

	explicit cached_reader(const resource_owner<_Type, _WritePolicy>& owner)
		: _owner(std::addressof(owner))
		, _seen_version(owner._version)
		, _snapshot(owner.read())
	{
	}

	const resource_owner<_Type, _WritePolicy>* _owner = nullptr;
	std::uint64_t _seen_version = stale_version;
	std::shared_ptr<const _Type> _snapshot;
};

/// <summary>
/// Owns a resource as an immutable snapshot: readers never wait for a writer, every write publishes a new copy of the whole resource.
/// </summary>
template <class _Type, write_policy _WritePolicy = write_policy::single_writer>
class resource_owner
{
public:
	using value_type = _Type;
	using snapshot_type = std::shared_ptr<const _Type>;

	resource_owner()
		requires std::default_initializable<_Type>
		: _current(std::make_shared<_Type>())
	{
	}

	explicit resource_owner(_Type value)
		: _current(std::make_shared<_Type>(std::move(value)))
	{
	}

	template <class... _Args>
		requires std::constructible_from<_Type, _Args...>
	explicit resource_owner(std::in_place_t, _Args&&... args)
		: _current(std::make_shared<_Type>(std::forward<_Args>(args)...))
	{
	}

	resource_owner(const resource_owner&) = delete;
	resource_owner(resource_owner&&) = delete;
	resource_owner& operator=(const resource_owner&) = delete;
	resource_owner& operator=(resource_owner&&) = delete;
	~resource_owner() = default;

	/// <summary>
	/// The snapshot stays unchanged while it is held. Every call writes the shared reference count; a reading thread can use reader() instead.
	/// </summary>
	[[nodiscard]] snapshot_type read() const
	{
		return _current.load();
	}

	[[nodiscard]] cached_reader<_Type, _WritePolicy> reader() const
	{
		return cached_reader<_Type, _WritePolicy>(*this);
	}

	/// <summary>
	/// Holds the writer lock until the handle is destroyed: another writer() or update() from the same thread deadlocks.
	/// </summary>
	[[nodiscard]] resource_writer<_Type> writer()
		requires(_WritePolicy == write_policy::single_writer) && std::copy_constructible<_Type>
	{
		return resource_writer<_Type>(*this);
	}

	/// <summary>
	/// Publishes nothing if the callable throws. With optimistic it runs again after a conflicting write, so it must have no side effects.
	/// </summary>
	template <class _Callable>
		requires std::invocable<_Callable&, _Type&> && std::copy_constructible<_Type>
	snapshot_type update(_Callable&& callable)
	{
		if constexpr (_WritePolicy == write_policy::single_writer)
		{
			std::lock_guard lock(_writer_mutex);
			auto draft = std::make_shared<_Type>(*read());
			std::invoke(callable, *draft);
			snapshot_type published = std::move(draft);
			_publish(published);
			return published;
		}
		else
		{
			auto expected = read();
			while (true)
			{
				auto draft = std::make_shared<_Type>(*expected);
				std::invoke(callable, *draft);
				snapshot_type published = std::move(draft);
				if (_current.compare_exchange_strong(expected, published))
				{
					_version++;
					return published;
				}
			}
		}
	}

private:
	friend class resource_writer<_Type>;
	friend class cached_reader<_Type, _WritePolicy>;

	void _publish(snapshot_type published)
	{
		_current.store(std::move(published));
		_version++;
	}

	std::atomic<snapshot_type> _current;
	std::atomic<std::uint64_t> _version = 0;
	JANECEKVIT_NO_UNIQUE_ADDRESS std::conditional_t<_WritePolicy == write_policy::single_writer, std::mutex, std::monostate> _writer_mutex;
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

#endif
