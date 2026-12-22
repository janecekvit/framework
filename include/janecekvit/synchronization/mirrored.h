/*
Copyright (c) 2026 Vit Janecek. All rights reserved.

mirrored.h
Purpose:	header file contains a mirrored owner (the left-right algorithm): two instances of a resource, readers that never wait
			and writers that apply every change to both instances

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.00 8/12/2026
*/

#pragma once
#include "janecekvit/utility/finally.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <set>
#include <stack>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324)
#endif

/// <summary>Mirrored owners (the left-right algorithm): readers never wait, writers apply each change to both instances of the resource.</summary>
namespace janecekvit::synchronization::mirrored
{
namespace details
{
inline constexpr std::size_t cache_line_size = 64;
inline constexpr std::size_t no_indicator = 2;
inline constexpr std::size_t yields_before_sleep = 128;

struct alignas(cache_line_size) read_indicator_stripe
{
	std::atomic<std::uint64_t> readers = 0;
};

template <class _Type>
struct alignas(cache_line_size) padded_instance
{
	_Type value;
};

[[nodiscard]] inline std::size_t reader_stripe_hint() noexcept
{
	static std::atomic<std::size_t> next_hint = 0;
	thread_local const std::size_t hint = next_hint++;
	return hint;
}

#if !defined(NDEBUG)
struct owner_access
{
	const void* owner = nullptr;
	const owner_access* previous = nullptr;
};

[[nodiscard]] inline const owner_access*& innermost_owner_access() noexcept
{
	thread_local const owner_access* innermost = nullptr;
	return innermost;
}

[[nodiscard]] inline bool is_accessing(const void* owner) noexcept
{
	for (const owner_access* access = innermost_owner_access(); access; access = access->previous)
	{
		if (access->owner == owner)
			return true;
	}

	return false;
}

class [[nodiscard]] owner_access_scope
{
public:
	explicit owner_access_scope(const void* owner) noexcept
		: _access{ owner, innermost_owner_access() }
	{
		innermost_owner_access() = &_access;
	}

	owner_access_scope(const owner_access_scope&) = delete;
	owner_access_scope(owner_access_scope&&) = delete;
	owner_access_scope& operator=(const owner_access_scope&) = delete;
	owner_access_scope& operator=(owner_access_scope&&) = delete;

	~owner_access_scope()
	{
		innermost_owner_access() = _access.previous;
	}

private:
	owner_access _access;
};
#endif

class read_indicator
{
public:
	read_indicator()
		: _stripe_count(std::bit_ceil((std::max)(std::thread::hardware_concurrency(), 1u)))
		, _stripes(std::make_unique<read_indicator_stripe[]>(2 * _stripe_count))
	{
	}

	[[nodiscard]] std::atomic<std::uint64_t>& stripe(std::size_t indicator, std::size_t hint) const noexcept
	{
		return _stripes[indicator * _stripe_count + (hint & (_stripe_count - 1))].readers;
	}

	[[nodiscard]] bool empty(std::size_t indicator) const noexcept
	{
		for (std::size_t stripe_index = 0; stripe_index < _stripe_count; stripe_index++)
		{
			if (_stripes[indicator * _stripe_count + stripe_index].readers != 0)
				return false;
		}

		return true;
	}

private:
	std::size_t _stripe_count = 1;
	std::unique_ptr<read_indicator_stripe[]> _stripes;
};
} // namespace details

/// <summary>
/// Owns two instances of a resource: read() never waits for a writer's work, update() applies each change to both instances.
/// </summary>
template <class _Type>
	requires std::copy_constructible<_Type> && std::assignable_from<_Type&, const _Type&>
class resource_owner
{
public:
	using value_type = _Type;

	resource_owner()
		requires std::default_initializable<_Type>
		: resource_owner(_Type())
	{
	}

	explicit resource_owner(_Type value)
		: _instances{ details::padded_instance<_Type>{ value }, details::padded_instance<_Type>{ std::move(value) } }
	{
	}

	template <class... _Args>
		requires std::constructible_from<_Type, _Args...>
	explicit resource_owner(std::in_place_t, _Args&&... args)
		: resource_owner(_Type(std::forward<_Args>(args)...))
	{
	}

	resource_owner(const resource_owner&) = delete;
	resource_owner(resource_owner&&) = delete;
	resource_owner& operator=(const resource_owner&) = delete;
	resource_owner& operator=(resource_owner&&) = delete;
	~resource_owner() = default;

	/// <summary>
	/// Calls the callable with the readable instance and returns its result by value. Never waits for a writer,
	/// but a long read delays every update() until it returns.
	/// </summary>
	template <class _Reader>
		requires std::invocable<_Reader&, const _Type&>
	std::remove_cvref_t<std::invoke_result_t<_Reader&, const _Type&>> read(_Reader&& reader) const
	{
#if !defined(NDEBUG)
		const details::owner_access_scope access(this);
#endif
		const std::size_t indicator = _active_indicator;
		auto& readers = _read_indicator.stripe(indicator, details::reader_stripe_hint());
		readers++;
		const auto departure = utility::make_finally([this, &readers, indicator]()
			{
				readers--;
				if (_awaited_indicator == indicator)
					_wake_writer();
			});
		return std::invoke(reader, std::as_const(_instances[_readable_instance].value));
	}

	/// <summary>
	/// Applies the callable to the hidden instance, switches readers to it, waits until running reads have left the other
	/// instance and applies the callable there too: it runs twice and must be deterministic. Writers are serialized.
	/// A throw from the first run publishes nothing, a throw from the second keeps the change; both instances end equal.
	/// Called from inside read() or update() of the same owner it deadlocks; without NDEBUG it throws std::logic_error instead.
	/// </summary>
	template <class _Writer>
		requires std::invocable<_Writer&, _Type&>
	void update(_Writer&& writer)
	{
#if !defined(NDEBUG)
		if (details::is_accessing(this))
			throw std::logic_error("mirrored::resource_owner::update() called from inside read() or update() of the same owner");
		const details::owner_access_scope access(this);
#endif
		std::lock_guard lock(_writer_mutex);
		const std::size_t readable = _readable_instance;
		const std::size_t writable = readable ^ 1;
		if (_writable_diverged)
			_resynchronize(writable, readable);

		_apply(writer, writable, readable);
		_readable_instance = writable;
		_wait_for_readers_to_leave();
		_apply(writer, readable, writable);
	}

private:
	template <class _Writer>
	void _apply(_Writer& writer, std::size_t target, std::size_t source)
	{
		try
		{
			std::invoke(writer, _instances[target].value);
		}
		catch (...)
		{
			_resynchronize(target, source);
			throw;
		}
	}

	void _resynchronize(std::size_t target, std::size_t source)
	{
		_writable_diverged = true;
		_instances[target].value = _instances[source].value;
		_writable_diverged = false;
	}

	void _wait_for_readers_to_leave()
	{
		const std::size_t previous_indicator = _active_indicator;
		const std::size_t next_indicator = previous_indicator ^ 1;
		_wait_until_empty(next_indicator);
		_active_indicator = next_indicator;
		_wait_until_empty(previous_indicator);
	}

	void _wait_until_empty(std::size_t indicator)
	{
		for (std::size_t attempt = 0; attempt < details::yields_before_sleep; attempt++)
		{
			if (_read_indicator.empty(indicator))
				return;

			std::this_thread::yield();
		}

		std::unique_lock lock(_departure_mutex);
		_awaited_indicator = indicator;
		_departure.wait(lock, [this, indicator]()
			{
				return _read_indicator.empty(indicator);
			});
		_awaited_indicator = details::no_indicator;
	}

	void _wake_writer() const
	{
		{
			std::lock_guard lock(_departure_mutex);
		}

		_departure.notify_one();
	}

	std::array<details::padded_instance<_Type>, 2> _instances;
	details::read_indicator _read_indicator;
	alignas(details::cache_line_size) std::atomic<std::size_t> _readable_instance = 0;
	std::atomic<std::size_t> _active_indicator = 0;
	std::atomic<std::size_t> _awaited_indicator = details::no_indicator;

	// The instance readers do not see may differ from the readable one only while _writable_diverged is set.
	alignas(details::cache_line_size) std::mutex _writer_mutex;
	bool _writable_diverged = false;
	mutable std::mutex _departure_mutex;
	mutable std::condition_variable _departure;
};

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

} // namespace janecekvit::synchronization::mirrored

#if defined(_MSC_VER)
#if defined(NDEBUG)
#pragma detect_mismatch("janecekvit_mirrored_checks", "disabled")
#else
#pragma detect_mismatch("janecekvit_mirrored_checks", "enabled")
#endif
#pragma warning(pop)
#endif
