/*
Copyright (c) 2025 Vit Janecek. All rights reserved.

lock_owner.h
Purpose:	header file contains lock ownership tracking for concurrent containers.
			A copy of a lock owner shares the mutex with the original.

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 2.04 9/1/2022
*/

#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/signal.h"
#include "janecekvit/utility/finally.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <source_location>
#include <stop_token>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <variant>

namespace janecekvit::synchronization
{
template <class _Type>
concept is_supported_mutex = constraints::is_shared_mutex_type<_Type> || constraints::is_mutex_type<_Type>;

template <typename _Policy>
concept lock_tracking_policy = requires {
	{ _Policy::is_compile_time } -> std::convertible_to<bool>;
	{ _Policy::should_track() } -> std::convertible_to<bool>;
};

/// <summary>
/// One lock acquisition: mutex type, resource type, source location, thread and time.
/// </summary>
class lock_information
{
public:
	std::type_index MutexType = typeid(void);
	std::source_location Location;
	std::thread::id ThreadId = std::this_thread::get_id();
	std::chrono::system_clock::time_point AcquiredAt = std::chrono::system_clock::now();

	std::optional<std::type_index> ResourceType;
};

namespace details
{
template <class _MutexType>
struct lock_records
{
	using concurrent_records = std::conditional_t<constraints::is_shared_mutex_type<_MutexType>, std::unordered_map<void*, lock_information>, std::monostate>;

	std::mutex mutex;
	std::optional<lock_information> exclusive;
	concurrent_records concurrent;

	const lock_information& push_exclusive(lock_information&& information)
	{
		std::lock_guard lock(mutex);
		return exclusive.emplace(std::move(information));
	}

	std::optional<lock_information> pop_exclusive() noexcept
	{
		std::lock_guard lock(mutex);
		return std::exchange(exclusive, std::nullopt);
	}

	const lock_information& push_concurrent(void* holder, lock_information&& information)
	{
		std::lock_guard lock(mutex);
		return concurrent.emplace(holder, std::move(information)).first->second;
	}

	auto pop_concurrent(void* holder) noexcept
	{
		std::lock_guard lock(mutex);
		return concurrent.extract(holder);
	}

	template <class _Record>
	void restore_concurrent(_Record&& record)
	{
		std::lock_guard lock(mutex);
		concurrent.insert(std::forward<_Record>(record));
	}

	void move_concurrent(void* old_holder, void* new_holder)
	{
		std::lock_guard lock(mutex);
		auto record = concurrent.extract(old_holder);
		if (record.empty())
			return;

		record.key() = new_holder;
		concurrent.insert(std::move(record));
	}
};
} // namespace details

/// <summary>
/// Called on every tracked lock acquisition with its details and the address of the acquired mutex.
/// </summary>
using lock_event_callback = std::function<void(
	const lock_information& lock_info,
	const void* mutex_ptr)>;

/// <summary>
/// Process-wide logging callback shared by the tracking policies.
/// </summary>
class lock_logging_support
{
	template <class, lock_tracking_policy, class>
	friend class lock_holder_base;

public:
	/// <summary>
	/// Replaces the callback for all tracking policies; exceptions it throws are swallowed.
	/// It runs under the lock just acquired, so it must not lock that owner; locks it takes itself are not reported.
	/// </summary>
	static void set_logging_callback(lock_event_callback&& callback)
	{
		_install(std::move(callback));
	}

	static void clear_logging_callback()
	{
		_install(std::nullopt);
	}

private:
	using replacement = std::optional<lock_event_callback>;

	struct running_callback
	{
		std::optional<replacement> requested;
	};

	struct logging_state
	{
		std::mutex mutex;
		std::condition_variable replaced_finished;
		std::shared_ptr<const lock_event_callback> callback;
		std::uint64_t generation = 0;
		std::size_t running = 0;
		std::size_t running_replaced = 0;
	};

	static void _install(replacement&& callback)
	{
		if (auto* running = _running_callback())
		{
			running->requested = std::move(callback);
			return;
		}

		const auto replaced = _replace(std::move(callback));
		logging_state& state = _logging_state();
		std::unique_lock lock(state.mutex);
		state.replaced_finished.wait(lock, [&state]()
			{
				return state.running_replaced == 0;
			});
	}

	static std::shared_ptr<const lock_event_callback> _replace(replacement&& callback)
	{
		auto installed = callback ? std::make_shared<const lock_event_callback>(std::move(*callback)) : nullptr;
		logging_state& state = _logging_state();
		std::lock_guard lock(state.mutex);
		_has_logging_callback().store(installed != nullptr, std::memory_order_release);
		state.callback.swap(installed);
		state.running_replaced += std::exchange(state.running, 0);
		++state.generation;
		return installed;
	}

	static void _log_event(const lock_information& lock_info, const void* mutex_ptr) noexcept
	{
		if (!_has_logging_callback().load(std::memory_order_acquire) || _running_callback())
			return;

		running_callback running;
		_running_callback() = &running;
		try
		{
			logging_state& state = _logging_state();
			std::unique_lock lock(state.mutex);
			if (auto callback = state.callback)
			{
				const auto generation = state.generation;
				++state.running;
				lock.unlock();
				const auto finished = utility::make_finally([&]()
					{
						callback.reset();
						lock.lock();
						if (generation == state.generation)
							--state.running;
						else if (--state.running_replaced == 0)
							state.replaced_finished.notify_all();
					});
				(*callback)(lock_info, mutex_ptr);
			}
		}
		catch (...)
		{
		}
		_running_callback() = nullptr;

		try
		{
			if (running.requested)
				std::ignore = _replace(std::move(*running.requested));
		}
		catch (...)
		{
		}
	}

	static running_callback*& _running_callback() noexcept
	{
		thread_local running_callback* running = nullptr;
		return running;
	}

	static logging_state& _logging_state()
	{
		static logging_state& state = *new logging_state;
		static const auto release_at_exit = utility::make_finally(clear_logging_callback);
		return state;
	}

	static std::atomic<bool>& _has_logging_callback()
	{
		static std::atomic<bool> has_callback{ false };
		return has_callback;
	}
};

/// <summary>
/// Compile-time policy: tracking disabled.
/// </summary>
struct lock_tracking_disabled
{
	static constexpr bool is_compile_time = true;

	static constexpr bool should_track() noexcept
	{
		return false;
	}
};

/// <summary>
/// Compile-time policy: tracking and logging enabled.
/// </summary>
struct lock_tracking_enabled : lock_logging_support
{
	static constexpr bool is_compile_time = true;

	static constexpr bool should_track() noexcept
	{
		return true;
	}
};

/// <summary>
/// Runtime policy: tracking switched on and off process-wide, disabled by default.
/// </summary>
struct lock_tracking_runtime : lock_logging_support
{
	static constexpr bool is_compile_time = false;

	static bool should_track() noexcept
	{
		return _enabled_tracking().load(std::memory_order_acquire);
	}

	static void enable_tracking() noexcept
	{
		_enabled_tracking().store(true, std::memory_order_release);
	}

	static void disable_tracking() noexcept
	{
		_enabled_tracking().store(false, std::memory_order_release);
	}

private:
	static std::atomic<bool>& _enabled_tracking()
	{
		static std::atomic<bool> enabled_tracking{ false };
		return enabled_tracking;
	}
};

template <is_supported_mutex _MutexType, lock_tracking_policy _Policy = lock_tracking_disabled>
class lock_owner_base;

/// <summary>
/// Common part of the exclusive and concurrent lock holders.
/// </summary>
template <class _Type, lock_tracking_policy _Policy, class _LockType>
class lock_holder_base
{
public:
	~lock_holder_base()
	{
		_drop_tracking();
	}

	constexpr lock_holder_base(lock_owner_base<_Type, _Policy>& owner, bool tracking_enabled, _LockType&& lock) noexcept
		: _records(_records_of(owner))
		, _tracking_enabled(tracking_enabled)
		, _lock(std::move(lock))
	{
	}

	constexpr lock_holder_base(lock_owner_base<_Type, _Policy>& owner, bool tracking_enabled, _LockType&& lock, std::type_index&& resource_type) noexcept
		requires(!_Policy::is_compile_time || _Policy::should_track())
		: lock_holder_base(owner, tracking_enabled, std::move(lock))
	{
		_resourceType = std::move(resource_type);
	}

	lock_holder_base(const lock_holder_base&) = delete;
	lock_holder_base(lock_holder_base&&) = delete;
	lock_holder_base& operator=(const lock_holder_base&) = delete;
	lock_holder_base& operator=(lock_holder_base&&) = delete;

	constexpr void unlock()
	{
		_check_ownership();
		_drop_tracking();
		_lock.unlock();
	}

	constexpr void lock(std::source_location location = std::source_location::current())
	{
		_check_deadlock();
		_lock.lock();
		_tracking_enabled = _should_track();
		_track_acquired(std::move(location));
	}

	[[nodiscard]] constexpr bool try_lock(std::source_location location = std::source_location::current())
	{
		_check_deadlock();
		const bool locked = _lock.try_lock();
		if (locked)
		{
			_tracking_enabled = _should_track();
			_track_acquired(std::move(location));
		}

		return locked;
	}

	template <class _Condition, class _Predicate>
		requires constraints::condition_variable_type<_Condition> && constraints::condition_variable_notify<_Condition, _LockType>
	constexpr decltype(auto) wait(_Condition& condition, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait(_lock, std::forward<_Predicate>(predicate));
			});
	}

	template <class _Condition>
		requires constraints::condition_variable_type<_Condition> && constraints::condition_variable_notify<_Condition, _LockType>
	constexpr decltype(auto) wait(_Condition& condition) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait(_lock);
			});
	}

	template <constraints::condition_variable_type _Condition, class _Rep, class _Period>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	[[nodiscard]] decltype(auto) wait_for(_Condition& condition, const std::chrono::duration<_Rep, _Period>& rel_time) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait_until(_lock, details::steady_deadline(rel_time));
			});
	}

	template <constraints::condition_variable_type _Condition, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	[[nodiscard]] decltype(auto) wait_for(_Condition& condition, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait_until(_lock, details::steady_deadline(rel_time), std::forward<_Predicate>(predicate));
			});
	}

#if defined(JANECEKVIT_HAS_JTHREAD)
	template <std::same_as<std::condition_variable_any> _Condition, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	decltype(auto) wait(_Condition& condition, std::stop_token stop_token, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait(_lock, std::move(stop_token), std::forward<_Predicate>(predicate));
			});
	}

	template <std::same_as<std::condition_variable_any> _Condition, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	[[nodiscard]] decltype(auto) wait_for(_Condition& condition, std::stop_token stop_token, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait_until(_lock, std::move(stop_token), details::steady_deadline(rel_time), std::forward<_Predicate>(predicate));
			});
	}
#endif // JANECEKVIT_HAS_JTHREAD

	[[nodiscard]] constexpr bool owns_lock() const noexcept
	{
		return _lock.owns_lock();
	}

	[[nodiscard]] explicit operator bool() const noexcept
	{
		return owns_lock();
	}

protected:
	constexpr lock_holder_base(details::lock_records<_Type>* records, bool tracking_enabled, _LockType&& lock) noexcept
		: _records(records)
		, _tracking_enabled(tracking_enabled)
		, _lock(std::move(lock))
	{
	}

	constexpr void _check_deadlock() const
	{
		if (_lock.owns_lock())
			throw std::system_error(std::make_error_code(std::errc::resource_deadlock_would_occur), "lock_holder already owns the resource!");
	}

	constexpr void _check_ownership() const
	{
		if (!_lock.owns_lock())
			throw std::system_error(std::make_error_code(std::errc::operation_not_permitted), "lock_holder does not own the resource!");
	}

	template <class _Wait>
	decltype(auto) _wait_untracked(_Wait&& wait) const
	{
		if constexpr (std::is_same_v<_LockType, std::unique_lock<_Type>> && _needs_runtime_tracking())
		{
			if (auto record = _tracking_enabled ? _records->pop_exclusive() : std::nullopt; record.has_value())
			{
				const auto restore = utility::make_finally([this, &record]()
					{
						record->ThreadId = std::this_thread::get_id();
						record->AcquiredAt = std::chrono::system_clock::now();
						_records->push_exclusive(std::move(*record));
					});
				return wait();
			}
		}

		if constexpr (std::is_same_v<_LockType, std::shared_lock<_Type>> && _needs_runtime_tracking())
		{
			if (_tracking_enabled)
			{
				auto record = _records->pop_concurrent(const_cast<lock_holder_base*>(this));
				const auto restore = utility::make_finally([this, &record]()
					{
						_records->restore_concurrent(std::move(record));
					});
				return wait();
			}
		}

		return wait();
	}

	void _track_acquired(std::source_location&& location)
	{
		if constexpr (_needs_runtime_tracking())
		{
			if (!_tracking_enabled)
				return;

			try
			{
				_log_lock_event(_push_lock_details(typeid(_Type), std::move(location)));
			}
			catch (...)
			{
				_tracking_enabled = false;
				_lock.unlock();
				throw;
			}
		}
	}

	void _drop_tracking() noexcept
	{
		if constexpr (_needs_runtime_tracking())
		{
			if (_tracking_enabled && _lock.owns_lock())
				_pop_lock_details();
		}
		_tracking_enabled = false;
	}

	void _log_lock_event(const lock_information& lock_info) const
	{
		if constexpr (_needs_runtime_tracking())
			_Policy::_log_event(lock_info, _lock.mutex());
	}

	static constexpr bool _should_track() noexcept
	{
		return _Policy::should_track();
	}

	static constexpr bool _needs_runtime_tracking() noexcept
	{
		return !_Policy::is_compile_time || _Policy::should_track();
	}

	const lock_information& _push_lock_details(std::type_index&& mutex_type, std::source_location&& location)
		requires(_needs_runtime_tracking())
	{
		auto information = lock_information{
			std::move(mutex_type),
			std::move(location),
			std::this_thread::get_id(),
			std::chrono::system_clock::now(),
			_resourceType,
		};
		if constexpr (std::is_same_v<_LockType, std::unique_lock<_Type>>)
			return _records->push_exclusive(std::move(information));
		else
			return _records->push_concurrent(this, std::move(information));
	}

	void _pop_lock_details()
	{
		if constexpr (std::is_same_v<_LockType, std::unique_lock<_Type>>)
			std::ignore = _records->pop_exclusive();

		else if constexpr (std::is_same_v<_LockType, std::shared_lock<_Type>>)
			std::ignore = _records->pop_concurrent(this);
	}

	static constexpr details::lock_records<_Type>* _records_of([[maybe_unused]] const lock_owner_base<_Type, _Policy>& owner) noexcept
	{
		if constexpr (_needs_runtime_tracking())
			return owner._lock_details.get();
		else
			return nullptr;
	}

	details::lock_records<_Type>* _records = nullptr;
	bool _tracking_enabled = false;
	mutable _LockType _lock;

	std::conditional_t<!_Policy::is_compile_time || _Policy::should_track(), std::optional<std::type_index>, std::monostate> _resourceType;
};

/// <summary>
/// RAII holder of an exclusive lock on the mutex of a lock_owner_base.
/// </summary>
template <class _Type, lock_tracking_policy _Policy>
class [[nodiscard]] exclusive_lock_holder : public lock_holder_base<_Type, _Policy, std::unique_lock<_Type>>
{
private:
	using base_type = lock_holder_base<_Type, _Policy, std::unique_lock<_Type>>;
	using base_type::_lock;
	using base_type::_records;
	using base_type::_resourceType;
	using base_type::_tracking_enabled;

public:
	constexpr exclusive_lock_holder(lock_owner_base<_Type, _Policy>& owner)
		: base_type(owner, false, std::unique_lock<_Type>(*owner.get_mutex()))
	{
	}

	constexpr exclusive_lock_holder(lock_owner_base<_Type, _Policy>& owner, std::source_location&& location)
		: base_type(owner, base_type::_needs_runtime_tracking(), std::unique_lock<_Type>(*owner.get_mutex()))
	{
		this->_track_acquired(std::move(location));
	}

	constexpr exclusive_lock_holder(lock_owner_base<_Type, _Policy>& owner, std::source_location&& location, std::type_index&& resource_type)
		: base_type(owner, base_type::_needs_runtime_tracking(), std::unique_lock<_Type>(*owner.get_mutex()), std::move(resource_type))
	{
		this->_track_acquired(std::move(location));
	}

	constexpr exclusive_lock_holder(const exclusive_lock_holder&) noexcept = delete;

	constexpr exclusive_lock_holder(exclusive_lock_holder&& other) noexcept
		: base_type(other._records, other._tracking_enabled, std::move(other._lock))
	{
		_resourceType = other._resourceType;
		other._tracking_enabled = false;
	}

	constexpr exclusive_lock_holder& operator=(const exclusive_lock_holder&) noexcept = delete;

	constexpr exclusive_lock_holder& operator=(exclusive_lock_holder&& other) noexcept
	{
		if (this == std::addressof(other))
			return *this;

		this->_drop_tracking();
		_records = other._records;
		_lock = std::move(other._lock);
		_tracking_enabled = other._tracking_enabled;
		_resourceType = other._resourceType;
		other._tracking_enabled = false;
		return *this;
	}
};

/// <summary>
/// RAII holder of a shared lock on the mutex of a lock_owner_base.
/// </summary>
template <class _Type, lock_tracking_policy _Policy>
class [[nodiscard]] concurrent_lock_holder : public lock_holder_base<_Type, _Policy, std::shared_lock<_Type>>
{
private:
	using base_type = lock_holder_base<_Type, _Policy, std::shared_lock<_Type>>;
	using base_type::_lock;
	using base_type::_records;
	using base_type::_resourceType;
	using base_type::_tracking_enabled;

public:
	constexpr concurrent_lock_holder(lock_owner_base<_Type, _Policy>& owner)
		: base_type(owner, false, std::shared_lock<_Type>(*owner.get_mutex()))
	{
	}

	constexpr concurrent_lock_holder(lock_owner_base<_Type, _Policy>& owner, std::source_location&& location)
		: base_type(owner, base_type::_needs_runtime_tracking(), std::shared_lock<_Type>(*owner.get_mutex()))
	{
		this->_track_acquired(std::move(location));
	}

	constexpr concurrent_lock_holder(lock_owner_base<_Type, _Policy>& owner, std::source_location&& location, std::type_index&& resource_type)
		: base_type(owner, base_type::_needs_runtime_tracking(), std::shared_lock<_Type>(*owner.get_mutex()), std::move(resource_type))
	{
		this->_track_acquired(std::move(location));
	}

	constexpr concurrent_lock_holder(const concurrent_lock_holder&) noexcept = delete;

	constexpr concurrent_lock_holder(concurrent_lock_holder&& other) noexcept
		: base_type(other._records, other._tracking_enabled, std::move(other._lock))
	{
		_resourceType = other._resourceType;

		if constexpr (base_type::_needs_runtime_tracking())
		{
			if (_tracking_enabled && _lock.owns_lock())
				_records->move_concurrent(&other, this);
		}

		other._tracking_enabled = false;
	}

	constexpr concurrent_lock_holder& operator=(const concurrent_lock_holder&) noexcept = delete;

	constexpr concurrent_lock_holder& operator=(concurrent_lock_holder&& other) noexcept
	{
		if (this == std::addressof(other))
			return *this;

		this->_drop_tracking();
		_records = other._records;
		_lock = std::move(other._lock);
		_tracking_enabled = other._tracking_enabled;
		_resourceType = other._resourceType;

		if constexpr (base_type::_needs_runtime_tracking())
		{
			if (_tracking_enabled && _lock.owns_lock())
				_records->move_concurrent(&other, this);
		}

		other._tracking_enabled = false;

		return *this;
	}
};

/// <summary>
/// Lock acquisitions recorded by the holders of one owner.
/// Concurrent (per-holder) details exist only for a shared mutex.
/// </summary>
template <is_supported_mutex _MutexType>
class [[nodiscard]] owner_lock_details
{
	template <class, lock_tracking_policy, class>
	friend class lock_holder_base;

public:
	using exclusive_lock_details = std::optional<lock_information>;
	using concurrent_lock_details = std::conditional_t<constraints::is_shared_mutex_type<_MutexType>, std::unordered_map<void*, lock_information>, std::monostate>;
	using mutex_lock_details = std::shared_ptr<std::mutex>;

	virtual ~owner_lock_details() = default;

	owner_lock_details() = default;

	owner_lock_details(const owner_lock_details&) = default;

	owner_lock_details(owner_lock_details&& other) noexcept
		: owner_lock_details(std::as_const(other))
	{
	}

	owner_lock_details& operator=(const owner_lock_details&) = default;

	owner_lock_details& operator=(owner_lock_details&& other) noexcept
	{
		return *this = std::as_const(other);
	}

	[[nodiscard]] exclusive_lock_details get_exclusive_lock_details() const
	{
		std::lock_guard lock(_lock_details->mutex);
		return _lock_details->exclusive;
	}

	[[nodiscard]] concurrent_lock_details get_concurrent_lock_details() const
		requires(constraints::is_shared_mutex_type<_MutexType>)
	{
		std::lock_guard lock(_lock_details->mutex);
		return _lock_details->concurrent;
	}

private:
	std::shared_ptr<details::lock_records<_MutexType>> _lock_details = std::make_shared<details::lock_records<_MutexType>>();
};

/// <summary>
/// Owner of a mutex that hands out exclusive and concurrent lock holders and records their acquisitions as _Policy decides.
/// </summary>
template <is_supported_mutex _Type, lock_tracking_policy _Policy>
class [[nodiscard]] lock_owner_base : public std::conditional_t<_Policy::is_compile_time && !_Policy::should_track(), std::monostate, owner_lock_details<_Type>>
{
public:
	using policy_type = _Policy;
	using exclusive_holder_type = exclusive_lock_holder<_Type, _Policy>;
	using concurrent_holder_type = concurrent_lock_holder<_Type, _Policy>;

public:
	constexpr lock_owner_base() = default;

	~lock_owner_base()
	{
		if constexpr (!_Policy::is_compile_time || _Policy::should_track())
		{
			// Waits for running holders, so destroying a still locked owner deadlocks in debug instead of being undefined.
			if (_is_last_tracked_owner())
			{
				exclusive_lock_holder<_Type, _Policy> cleanup(*this);
			}
		}
	}

	lock_owner_base(const lock_owner_base&) = default;

	lock_owner_base(lock_owner_base&& other) noexcept
		: lock_owner_base(std::as_const(other))
	{
	}

	lock_owner_base& operator=(const lock_owner_base&) = default;

	lock_owner_base& operator=(lock_owner_base&& other) noexcept
	{
		return *this = std::as_const(other);
	}

	[[nodiscard]] constexpr auto exclusive()
		requires(_Policy::is_compile_time && !_Policy::should_track())
	{
		return exclusive_lock_holder<_Type, _Policy>(*this);
	}

	[[nodiscard]] constexpr auto exclusive(std::source_location location = std::source_location::current())
		requires(_Policy::is_compile_time && _Policy::should_track())
	{
		return exclusive_lock_holder<_Type, _Policy>(*this, std::move(location));
	}

	[[nodiscard]] auto exclusive(std::source_location location = std::source_location::current())
		requires(!_Policy::is_compile_time)
	{
		if (_Policy::should_track())
			return exclusive_lock_holder<_Type, _Policy>(*this, std::move(location));

		return exclusive_lock_holder<_Type, _Policy>(*this);
	}

	[[nodiscard]] constexpr auto concurrent() const
		requires(_Policy::is_compile_time && !_Policy::should_track() && constraints::is_shared_mutex_type<_Type>)
	{
		return concurrent_lock_holder<_Type, _Policy>(const_cast<lock_owner_base<_Type, _Policy>&>(*this));
	}

	[[nodiscard]] constexpr auto concurrent(std::source_location location = std::source_location::current()) const
		requires(_Policy::is_compile_time && _Policy::should_track() && constraints::is_shared_mutex_type<_Type>)
	{
		return concurrent_lock_holder<_Type, _Policy>(const_cast<lock_owner_base<_Type, _Policy>&>(*this), std::move(location));
	}

	[[nodiscard]] auto concurrent(std::source_location location = std::source_location::current()) const
		requires(!_Policy::is_compile_time && constraints::is_shared_mutex_type<_Type>)
	{
		if (_Policy::should_track())
			return concurrent_lock_holder<_Type, _Policy>(const_cast<lock_owner_base<_Type, _Policy>&>(*this), std::move(location));

		return concurrent_lock_holder<_Type, _Policy>(const_cast<lock_owner_base<_Type, _Policy>&>(*this));
	}

	[[nodiscard]] const std::shared_ptr<_Type>& get_mutex() const noexcept
	{
		return _mutex;
	}

protected:
	[[nodiscard]] bool _is_last_tracked_owner() const noexcept
	{
		return _Policy::should_track() && _mutex.use_count() == 1;
	}

private:
	std::shared_ptr<_Type> _mutex = std::make_shared<_Type>();
};

template <class _Type = std::shared_mutex>
using lock_owner_release = lock_owner_base<_Type, lock_tracking_disabled>;

template <class _Type = std::shared_mutex>
using lock_owner_debug = lock_owner_base<_Type, lock_tracking_enabled>;

template <class _Type = std::shared_mutex>
using lock_owner_runtime = lock_owner_base<_Type, lock_tracking_runtime>;

/// <summary>
/// lock_owner_runtime with SYNCHRONIZATION_RUNTIME_TRACKING, lock_owner_release with NDEBUG or SYNCHRONIZATION_NO_TRACKING, otherwise lock_owner_debug.
/// </summary>
#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
template <class _Type = std::shared_mutex>
using lock_owner = lock_owner_runtime<_Type>;
#elif defined(NDEBUG) || defined(SYNCHRONIZATION_NO_TRACKING)
template <class _Type = std::shared_mutex>
using lock_owner = lock_owner_release<_Type>;
#else
template <class _Type = std::shared_mutex>
using lock_owner = lock_owner_debug<_Type>;
#endif // SYNCHRONIZATION_RUNTIME_TRACKING

#if defined(_MSC_VER)
#if defined(SYNCHRONIZATION_RUNTIME_TRACKING)
#pragma detect_mismatch("janecekvit_lock_tracking", "runtime")
#elif defined(NDEBUG) || defined(SYNCHRONIZATION_NO_TRACKING)
#pragma detect_mismatch("janecekvit_lock_tracking", "disabled")
#else
#pragma detect_mismatch("janecekvit_lock_tracking", "enabled")
#endif
#endif

} // namespace janecekvit::synchronization
