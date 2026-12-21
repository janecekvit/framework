#pragma once
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/signal.h"

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <semaphore>
#include <set>
#include <type_traits>
#include <utility>

namespace janecekvit::synchronization
{

/// <summary>
/// Auto-reset signals named by the values of an enum and waited for together, like WaitForMultipleObjects on Windows.
/// A wait returns the signaled state with the lowest value and resets it; the other signaled states stay for the next waits.
/// </summary>
template <constraints::enum_type _Enum, class _SyncPrimitive = std::binary_semaphore>
	requires constraints::semaphore_type<_SyncPrimitive, 1> || constraints::condition_variable_type<_SyncPrimitive>
class wait_for_multiple_signals
{
public:
	wait_for_multiple_signals() = default;
	wait_for_multiple_signals(const wait_for_multiple_signals&) = delete;
	wait_for_multiple_signals(wait_for_multiple_signals&&) = delete;
	wait_for_multiple_signals& operator=(const wait_for_multiple_signals&) = delete;
	wait_for_multiple_signals& operator=(wait_for_multiple_signals&&) = delete;
	virtual ~wait_for_multiple_signals() = default;

	template <class _Lock>
		requires constraints::condition_variable_type<_SyncPrimitive>
	[[nodiscard]] _Enum wait(_Lock& lock) const
	{
		return wait(lock, _no_predicate);
	}

	/// <summary>
	/// A true predicate ends the wait as well; with no state signaled it returns the state that was signalized last,
	/// and the value 0 of the enum when none ever was.
	/// </summary>
	template <class _Lock, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] _Enum wait(_Lock& lock, _Predicate&& predicate) const
	{
		return *_wait_signaled(predicate, [this, &lock](auto&& released)
			{
				_primitive.wait(lock, released);
				return true;
			});
	}

	[[nodiscard]] _Enum wait() const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		return wait(_no_predicate);
	}

	/// <summary>
	/// A true predicate ends the wait as well; with no state signaled it returns the state that was signalized last,
	/// and the value 0 of the enum when none ever was.
	/// </summary>
	template <class _Predicate>
	[[nodiscard]] _Enum wait(_Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		return *_wait_signaled(predicate, [this](auto&& released)
			{
				_primitive.wait(released);
				return true;
			});
	}

	template <class _Lock, class _Rep, class _Period>
		requires constraints::condition_variable_type<_SyncPrimitive>
	[[nodiscard]] std::optional<_Enum> wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time) const
	{
		return wait_until(lock, details::steady_deadline(rel_time), _no_predicate);
	}

	template <class _Lock, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] std::optional<_Enum> wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		return wait_until(lock, details::steady_deadline(rel_time), predicate);
	}

	template <class _Rep, class _Period>
	[[nodiscard]] std::optional<_Enum> wait_for(const std::chrono::duration<_Rep, _Period>& rel_time) const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		return wait_until(details::steady_deadline(rel_time), _no_predicate);
	}

	template <class _Rep, class _Period, class _Predicate>
	[[nodiscard]] std::optional<_Enum> wait_for(const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		return wait_until(details::steady_deadline(rel_time), predicate);
	}

	template <class _Lock, class _Clock, class _Duration>
		requires constraints::condition_variable_type<_SyncPrimitive>
	[[nodiscard]] std::optional<_Enum> wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& timeout_time) const
	{
		return wait_until(lock, timeout_time, _no_predicate);
	}

	/// <returns>The state as wait() gives it, or std::nullopt when the time runs out first.</returns>
	template <class _Lock, class _Clock, class _Duration, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] std::optional<_Enum> wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& timeout_time, _Predicate&& predicate) const
	{
		return _wait_signaled(predicate, [this, &lock, &timeout_time](auto&& released)
			{
				return _primitive.wait_until(lock, timeout_time, released);
			});
	}

	template <class _Clock, class _Duration>
	[[nodiscard]] std::optional<_Enum> wait_until(const std::chrono::time_point<_Clock, _Duration>& timeout_time) const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		return wait_until(timeout_time, _no_predicate);
	}

	/// <returns>The state as wait() gives it, or std::nullopt when the time runs out first.</returns>
	template <class _Clock, class _Duration, class _Predicate>
	[[nodiscard]] std::optional<_Enum> wait_until(const std::chrono::time_point<_Clock, _Duration>& timeout_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		return _wait_signaled(predicate, [this, &timeout_time](auto&& released)
			{
				return _primitive.wait_until(timeout_time, released);
			});
	}

	/// <summary>
	/// Signals the state and releases one waiter. A state that is already signaled stays signaled once.
	/// </summary>
	void signalize(_Enum state)
	{
		{
			std::lock_guard lock(_signaled_mutex);
			_signaled.insert(state);
			_state = static_cast<std::underlying_type_t<_Enum>>(state);
		}

		_primitive.signalize();
	}

private:
	static constexpr auto _no_predicate = []() noexcept
	{
		return false;
	};

	template <class _Predicate, class _Wait>
	std::optional<_Enum> _wait_signaled(_Predicate& predicate, _Wait&& wait_released) const
	{
		for (;;)
		{
			const bool released = wait_released([this, &predicate]()
				{
					return predicate() || _is_any_signaled();
				});

			if (auto state = _take_signaled())
				return state;

			if (!released)
				return std::nullopt;

			if (predicate())
				return _get_state();
		}
	}

	bool _is_any_signaled() const
	{
		std::lock_guard lock(_signaled_mutex);
		return !_signaled.empty();
	}

	std::optional<_Enum> _take_signaled() const
	{
		std::unique_lock lock(_signaled_mutex);
		if (_signaled.empty())
			return std::nullopt;

		const _Enum state = *_signaled.begin();
		_signaled.erase(_signaled.begin());
		const bool others_signaled = !_signaled.empty();
		lock.unlock();

		if (others_signaled)
			_primitive.signalize();

		return state;
	}

	_Enum _get_state() const noexcept
	{
		return static_cast<_Enum>(_state.load());
	}

	mutable signal<_SyncPrimitive> _primitive;
	mutable std::mutex _signaled_mutex;
	mutable std::set<_Enum> _signaled;
	std::atomic<std::underlying_type_t<_Enum>> _state{};
};

} // namespace janecekvit::synchronization
