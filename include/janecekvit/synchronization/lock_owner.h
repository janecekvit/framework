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
#include <csignal>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <source_location>
#include <stop_token>
#include <system_error>
#include <thread>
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
		std::unique_lock lock(_logging_callback_mutex());
		_logging_callback() = std::move(callback);
		_has_logging_callback().store(true, std::memory_order_release);
	}

	static void clear_logging_callback()
	{
		std::unique_lock lock(_logging_callback_mutex());
		_logging_callback() = nullptr;
		_has_logging_callback().store(false, std::memory_order_release);
	}

private:
	static void _log_event(const lock_information& lock_info, const void* mutex_ptr) noexcept
	{
		if (!_has_logging_callback().load(std::memory_order_acquire))
			return;

		bool& running = _is_callback_running();
		if (running)
			return;

		running = true;
		try
		{
			std::shared_lock lock(_logging_callback_mutex(), std::try_to_lock);
			if (lock && _logging_callback())
			{
				_logging_callback()(lock_info, mutex_ptr);
			}
		}
		catch (...)
		{
		}
		running = false;
	}

	static bool& _is_callback_running() noexcept
	{
		thread_local bool running = false;
		return running;
	}

	static std::shared_mutex& _logging_callback_mutex()
	{
		static std::shared_mutex mutex;
		return mutex;
	}

	static lock_event_callback& _logging_callback()
	{
		static lock_event_callback callback;
		return callback;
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
		: _owner(&owner)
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
				return condition.wait_for(_lock, rel_time);
			});
	}

	template <constraints::condition_variable_type _Condition, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	[[nodiscard]] decltype(auto) wait_for(_Condition& condition, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait_for(_lock, rel_time, std::forward<_Predicate>(predicate));
			});
	}

#if defined(JANECEKVIT_HAS_JTHREAD)
	template <constraints::condition_variable_type _Condition, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	decltype(auto) wait(_Condition& condition, std::stop_token stop_token, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait(_lock, std::move(stop_token), std::forward<_Predicate>(predicate));
			});
	}

	template <constraints::condition_variable_type _Condition, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_notify<_Condition, _LockType>
	[[nodiscard]] decltype(auto) wait_for(_Condition& condition, std::stop_token stop_token, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		_check_ownership();
		return _wait_untracked([&]() -> decltype(auto)
			{
				return condition.wait_for(_lock, std::move(stop_token), rel_time, std::forward<_Predicate>(predicate));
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
			if (auto details = _tracking_enabled ? _owner->get_exclusive_lock_details() : std::nullopt; details.has_value())
			{
				_owner->_pop_exclusive_lock_details();
				const auto restore = utility::make_finally([this, &details]()
					{
						_owner->_push_exclusive_lock_details(std::type_index(details->MutexType), std::source_location(details->Location), details->ResourceType);
					});
				return wait();
			}
		}

		if constexpr (std::is_same_v<_LockType, std::shared_lock<_Type>> && _needs_runtime_tracking())
		{
			if (_tracking_enabled)
			{
				auto details = _owner->_pop_concurrent_lock_details(const_cast<lock_holder_base*>(this));
				const auto restore = utility::make_finally([this, &details]()
					{
						_owner->_restore_concurrent_lock_details(std::move(details));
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
			if (_tracking_enabled)
				_log_lock_event(_push_lock_details(typeid(_Type), std::move(location)));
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
			_Policy::_log_event(lock_info, _owner->get_mutex().get());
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
	{
		if constexpr (std::is_same_v<_LockType, std::unique_lock<_Type>>)
		{
			if constexpr (_needs_runtime_tracking())
			{
				return _owner->_push_exclusive_lock_details(std::move(mutex_type), std::move(location), _resourceType);
			}
		}
		else if constexpr (std::is_same_v<_LockType, std::shared_lock<_Type>>)
		{
			if constexpr (_needs_runtime_tracking())
			{
				return _owner->_push_concurrent_lock_details(this, std::move(mutex_type), std::move(location), _resourceType);
			}
		}
	}

	void _pop_lock_details()
	{
		if constexpr (std::is_same_v<_LockType, std::unique_lock<_Type>>)
			_owner->_pop_exclusive_lock_details();

		else if constexpr (std::is_same_v<_LockType, std::shared_lock<_Type>>)
			_owner->_pop_concurrent_lock_details(this);
	}

	lock_owner_base<_Type, _Policy>* _owner = nullptr;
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
	using base_type::_owner;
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
		: base_type(*other._owner, other._tracking_enabled, std::move(other._lock))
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
		_owner = other._owner;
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
	using base_type::_owner;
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
		: base_type(*other._owner, other._tracking_enabled, std::move(other._lock))
	{
		_resourceType = other._resourceType;

		if constexpr (base_type::_needs_runtime_tracking())
		{
			if (_tracking_enabled && _lock.owns_lock())
				_owner->_move_concurrent_lock_details(&other, this);
		}

		other._tracking_enabled = false;
	}

	constexpr concurrent_lock_holder& operator=(const concurrent_lock_holder&) noexcept = delete;

	constexpr concurrent_lock_holder& operator=(concurrent_lock_holder&& other) noexcept
	{
		if (this == std::addressof(other))
			return *this;

		this->_drop_tracking();
		_owner = other._owner;
		_lock = std::move(other._lock);
		_tracking_enabled = other._tracking_enabled;
		_resourceType = other._resourceType;

		if constexpr (base_type::_needs_runtime_tracking())
		{
			if (_tracking_enabled && _lock.owns_lock())
				_owner->_move_concurrent_lock_details(&other, this);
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

	template <class, lock_tracking_policy>
	friend class concurrent_lock_holder;

public:
	using exclusive_lock_details = std::optional<lock_information>;
	using concurrent_lock_details = std::conditional_t<constraints::is_shared_mutex_type<_MutexType>, std::unordered_map<void*, lock_information>, std::monostate>;
	using mutex_lock_details = std::shared_ptr<std::mutex>;

private:
	struct lock_details
	{
		std::mutex mutex;
		exclusive_lock_details exclusive;
		concurrent_lock_details concurrent;
	};

public:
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
	const lock_information& _push_exclusive_lock_details(std::type_index&& mutex_type, std::source_location&& location, std::optional<std::type_index> resource_type = {})
	{
		std::lock_guard lock(_lock_details->mutex);
		_lock_details->exclusive = lock_information{
			std::move(mutex_type),
			std::move(location),
			std::this_thread::get_id(),
			std::chrono::system_clock::now(),
			std::move(resource_type),
		};
		return *_lock_details->exclusive;
	}

	void _pop_exclusive_lock_details() noexcept
	{
		std::lock_guard lock(_lock_details->mutex);
		_lock_details->exclusive.reset();
	}

	const lock_information& _push_concurrent_lock_details(void* holder, std::type_index&& mutex_type, std::source_location&& location, std::optional<std::type_index> resource_type = {}) const
		requires(constraints::is_shared_mutex_type<_MutexType>)
	{
		std::lock_guard lock(_lock_details->mutex);
		auto information = lock_information{
			std::move(mutex_type),
			std::move(location),
			std::this_thread::get_id(),
			std::chrono::system_clock::now(),
			std::move(resource_type),
		};
		return _lock_details->concurrent.emplace(holder, std::move(information)).first->second;
	}

	auto _pop_concurrent_lock_details(void* holder) const noexcept
		requires(constraints::is_shared_mutex_type<_MutexType>)
	{
		std::lock_guard lock(_lock_details->mutex);
		return _lock_details->concurrent.extract(holder);
	}

	template <class _Node>
	void _restore_concurrent_lock_details(_Node&& details) const
		requires(constraints::is_shared_mutex_type<_MutexType>)
	{
		std::lock_guard lock(_lock_details->mutex);
		_lock_details->concurrent.insert(std::forward<_Node>(details));
	}

	void _move_concurrent_lock_details(void* old_holder, void* new_holder) const
		requires(constraints::is_shared_mutex_type<_MutexType>)
	{
		std::lock_guard lock(_lock_details->mutex);
		auto node = _lock_details->concurrent.extract(old_holder);
		if (node.empty())
			return;

		node.key() = new_holder;
		_lock_details->concurrent.insert(std::move(node));
	}

	std::shared_ptr<lock_details> _lock_details = std::make_shared<lock_details>();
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
