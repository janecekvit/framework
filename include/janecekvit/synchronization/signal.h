#pragma once
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/finally.h"

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <semaphore>
#include <tuple>
#include <type_traits>

namespace janecekvit::synchronization
{
namespace details
{
template <class _Rep, class _Period>
[[nodiscard]] std::chrono::steady_clock::time_point steady_deadline(const std::chrono::duration<_Rep, _Period>& rel_time)
{
	using clock_type = std::chrono::steady_clock;
	using float_seconds = std::chrono::duration<long double>;

	const auto now = clock_type::now();
	if (!(rel_time > rel_time.zero()))
		return now;

	const auto remaining = std::chrono::duration_cast<float_seconds>(clock_type::time_point::max() - now);
	if (!(std::chrono::duration_cast<float_seconds>(rel_time) < remaining - float_seconds(1)))
		return clock_type::time_point::max();

	return now + std::chrono::ceil<clock_type::duration>(rel_time);
}
} // namespace details

/// <summary>
/// Signal between threads over a condition variable or a counting semaphore of any size; it keeps at most one signal.
/// Auto reset consumes the signal with each released waiter; manual reset (condition variables only) keeps it until reset().
/// </summary>
template <typename _SyncPrimitive = std::binary_semaphore, bool _ManualReset = false>
	requires(constraints::semaphore_type<_SyncPrimitive> || constraints::condition_variable_type<_SyncPrimitive>) && (!(constraints::semaphore_type<_SyncPrimitive> && _ManualReset))
class signal
{
public:
	signal()
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
	}

	signal()
		requires constraints::semaphore_type<_SyncPrimitive>
		: _primitive(_SyncPrimitive{ 0 })
	{
	}

	signal(const signal&) = delete;
	signal(signal&&) = delete;
	signal& operator=(const signal&) = delete;
	signal& operator=(signal&&) = delete;
	virtual ~signal() = default;

	template <class _Lock>
	void wait(_Lock& lock) const
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
		wait(lock, _no_predicate);
	}

	template <class _Lock, class _Predicate>
	void wait(_Lock& lock, _Predicate&& predicate) const
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		const auto initial_version = _get_initial_version();

		_wait(lock, [this, initial_version, user_predicate = std::forward<_Predicate>(predicate)]() -> bool
			{
				return user_predicate() || _check_signal(initial_version);
			});
	}

	void wait() const
		requires constraints::semaphore_type<_SyncPrimitive>
	{
		wait(_no_predicate);
	}

	template <class _Predicate>
	void wait(_Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		const auto initial_version = _get_initial_version();

		while (!(predicate() || _check_signal(initial_version)))
			_primitive.acquire();

		_let_signalize_finish();
	}

	template <class _Lock, class _Rep, class _Period>
	[[nodiscard]] bool wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time) const
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
		return wait_until(lock, details::steady_deadline(rel_time), _no_predicate);
	}

	template <class _Lock, class _Rep, class _Period, class _Predicate>
	[[nodiscard]] bool wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		return wait_until(lock, details::steady_deadline(rel_time), std::forward<_Predicate>(predicate));
	}

	template <class _Rep, class _Period>
	[[nodiscard]] bool wait_for(const std::chrono::duration<_Rep, _Period>& rel_time) const
		requires constraints::semaphore_type<_SyncPrimitive>
	{
		return wait_until(details::steady_deadline(rel_time), _no_predicate);
	}

	template <class _Rep, class _Period, class _Predicate>
	[[nodiscard]] bool wait_for(const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		return wait_until(details::steady_deadline(rel_time), std::forward<_Predicate>(predicate));
	}

	template <class _Lock, class _Clock, class _Duration>
	[[nodiscard]] bool wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& abs_time) const
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
		return wait_until(lock, abs_time, _no_predicate);
	}

	template <class _Lock, class _Clock, class _Duration, class _Predicate>
	[[nodiscard]] bool wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& abs_time, _Predicate&& predicate) const
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		const auto initial_version = _get_initial_version();

		return _wait_until(lock, abs_time, [this, initial_version, user_predicate = std::forward<_Predicate>(predicate)]() -> bool
			{
				return user_predicate() || _check_signal(initial_version);
			});
	}

	template <class _Clock, class _Duration>
	[[nodiscard]] bool wait_until(const std::chrono::time_point<_Clock, _Duration>& abs_time) const
		requires constraints::semaphore_type<_SyncPrimitive>
	{
		return wait_until(abs_time, _no_predicate);
	}

	template <class _Clock, class _Duration, class _Predicate>
	[[nodiscard]] bool wait_until(const std::chrono::time_point<_Clock, _Duration>& abs_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive> && std::predicate<_Predicate>
	{
		auto user_predicate = std::forward<_Predicate>(predicate);
		const auto initial_version = _get_initial_version();

		bool released = true;
		while (!(user_predicate() || _check_signal(initial_version)))
		{
			if (!_primitive.try_acquire_until(abs_time))
			{
				released = user_predicate() || _check_signal(initial_version);
				break;
			}
		}

		_let_signalize_finish();
		return released;
	}

	void signalize()
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
		std::lock_guard lock(_state.state_mutex);
		_state.signalized.store(true, std::memory_order_release);
		_state.signal_version.fetch_add(1, std::memory_order_acq_rel);

		if constexpr (_ManualReset)
			_primitive.notify_all();
		else
			_primitive.notify_one();
	}

	void signalize_all()
		requires constraints::condition_variable_type<_SyncPrimitive>
	{
		std::lock_guard lock(_state.state_mutex);
		_state.signal_version.fetch_add(1, std::memory_order_acq_rel);

		// Auto reset: current waiters are released by the version; the flag is kept for a next waiter only when nobody waits.
		if constexpr (_ManualReset)
		{
			_state.signalized.store(true, std::memory_order_release);
		}
		else
		{
			_state.auto_reset_version.fetch_add(1, std::memory_order_acq_rel);
			if (_state.waiters == 0)
				_state.signalized.store(true, std::memory_order_release);
		}

		_primitive.notify_all();
	}

	void signalize()
		requires constraints::semaphore_type<_SyncPrimitive>
	{
		std::lock_guard lock(_state.state_mutex);
		_state.signalized.store(true, std::memory_order_release);
		_state.signal_version.fetch_add(1, std::memory_order_acq_rel);
		std::ignore = _primitive.try_acquire();
		_primitive.release();
	}

	void reset()
		requires _ManualReset
	{
		std::lock_guard lock(_state.state_mutex);
		_state.signalized.store(false, std::memory_order_release);
		_state.manual_reset_version.fetch_add(1, std::memory_order_acq_rel);
	}

	[[nodiscard]] bool is_signalized() const noexcept
	{
		return _state.signalized.load(std::memory_order_acquire);
	}

	[[nodiscard]] std::uint64_t get_signal_version() const noexcept
	{
		return _state.signal_version.load(std::memory_order_acquire);
	}

	[[nodiscard]] std::uint64_t get_reset_version() const noexcept
	{
		return _state.manual_reset_version.load(std::memory_order_acquire);
	}

private:
	static constexpr auto _no_predicate = []() noexcept
	{
		return false;
	};

	template <class _Lock, class _Predicate>
	void _wait(_Lock& lock, _Predicate&& predicate) const
	{
		for (;;)
		{
			std::unique_lock state_lock(_state.state_mutex);
			if (predicate())
				return;

			lock.unlock();
			++_state.waiters;
			_primitive.wait(state_lock);
			--_state.waiters;
			state_lock.unlock();
			lock.lock();
		}
	}

	template <class _Lock, class _Clock, class _Duration, class _Predicate>
	bool _wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& abs_time, _Predicate&& predicate) const
	{
		for (bool timed_out = false;;)
		{
			std::unique_lock state_lock(_state.state_mutex);
			if (predicate())
				return true;

			if (timed_out)
				return false;

			lock.unlock();
			++_state.waiters;
			timed_out = _primitive.wait_until(state_lock, abs_time) == std::cv_status::timeout;
			--_state.waiters;
			state_lock.unlock();
			lock.lock();
		}
	}

	void _let_signalize_finish() const
	{
		std::lock_guard lock(_state.state_mutex);
	}

	std::uint64_t _get_initial_version() const noexcept
		requires _ManualReset
	{
		return _state.signal_version.load(std::memory_order_acquire);
	}

	std::uint64_t _get_initial_version() const noexcept
		requires(!_ManualReset)
	{
		return _state.auto_reset_version.load(std::memory_order_acquire);
	}

	bool _check_signal(std::uint64_t initial_version) const noexcept
		requires _ManualReset
	{
		if (_state.signal_version.load(std::memory_order_acquire) != initial_version)
			return true;

		return _state.signalized.load(std::memory_order_acquire);
	}

	bool _check_signal(std::uint64_t initial_version) const noexcept
		requires(!_ManualReset)
	{
		if (_state.auto_reset_version.load(std::memory_order_acquire) != initial_version)
			return true;

		return _state.signalized.exchange(false, std::memory_order_acq_rel);
	}

	struct signal_state
	{
		mutable std::mutex state_mutex;
		std::atomic<bool> signalized{ false };
		std::atomic<std::uint64_t> signal_version{ 0 };
		std::atomic<std::uint64_t> auto_reset_version{ 0 };
		std::atomic<std::uint64_t> manual_reset_version{ 0 };
		// Guarded by state_mutex.
		std::uint64_t waiters = 0;
	};

	mutable _SyncPrimitive _primitive;
	mutable signal_state _state;
};

template <class _Type, class _InnerType = std::binary_semaphore>
concept signal_type = std::is_same_v<_Type, janecekvit::synchronization::signal<_InnerType>>;

} // namespace janecekvit::synchronization
