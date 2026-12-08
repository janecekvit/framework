#pragma once
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/synchronization/signal.h"

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <optional>
#include <type_traits>
#include <unordered_set>

namespace janecekvit::synchronization
{

/// <summary>
/// Signal that carries an enum state: signalize stores the state and every completed wait returns the last stored one.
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
		_primitive.wait(lock);
		return _get_state();
	}

	template <class _Lock, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] _Enum wait(_Lock& lock, _Predicate&& predicate) const
	{
		_primitive.wait(lock, std::forward<_Predicate>(predicate));
		return _get_state();
	}

	[[nodiscard]] _Enum wait() const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		_primitive.wait();
		return _get_state();
	}

	template <class _Predicate>
	[[nodiscard]] _Enum wait(_Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		_primitive.wait(std::forward<_Predicate>(predicate));
		return _get_state();
	}

	template <class _Lock, class _Rep, class _Period>
		requires constraints::condition_variable_type<_SyncPrimitive>
	[[nodiscard]] std::optional<_Enum> wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time) const
	{
		if (_primitive.wait_for(lock, rel_time))
			return _get_state();
		return {};
	}

	template <class _Lock, class _Rep, class _Period, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] std::optional<_Enum> wait_for(_Lock& lock, const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
	{
		if (_primitive.wait_for(lock, rel_time, std::forward<_Predicate>(predicate)))
			return _get_state();
		return {};
	}

	template <class _Rep, class _Period>
	[[nodiscard]] std::optional<_Enum> wait_for(const std::chrono::duration<_Rep, _Period>& rel_time) const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		if (_primitive.wait_for(rel_time))
			return _get_state();
		return {};
	}

	template <class _Rep, class _Period, class _Predicate>
	[[nodiscard]] std::optional<_Enum> wait_for(const std::chrono::duration<_Rep, _Period>& rel_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		if (_primitive.wait_for(rel_time, std::forward<_Predicate>(predicate)))
			return _get_state();
		return {};
	}

	template <class _Lock, class _Clock, class _Duration>
		requires constraints::condition_variable_type<_SyncPrimitive>
	[[nodiscard]] std::optional<_Enum> wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& timeout_time) const
	{
		if (_primitive.wait_until(lock, timeout_time))
			return _get_state();
		return {};
	}

	template <class _Lock, class _Clock, class _Duration, class _Predicate>
		requires constraints::condition_variable_type<_SyncPrimitive> && std::predicate<_Predicate>
	[[nodiscard]] std::optional<_Enum> wait_until(_Lock& lock, const std::chrono::time_point<_Clock, _Duration>& timeout_time, _Predicate&& predicate) const
	{
		if (_primitive.wait_until(lock, timeout_time, std::forward<_Predicate>(predicate)))
			return _get_state();
		return {};
	}

	template <class _Clock, class _Duration>
	[[nodiscard]] std::optional<_Enum> wait_until(const std::chrono::time_point<_Clock, _Duration>& timeout_time) const
		requires constraints::semaphore_type<_SyncPrimitive, 1>
	{
		if (_primitive.wait_until(timeout_time))
			return _get_state();
		return {};
	}

	template <class _Clock, class _Duration, class _Predicate>
	[[nodiscard]] std::optional<_Enum> wait_until(const std::chrono::time_point<_Clock, _Duration>& timeout_time, _Predicate&& predicate) const
		requires constraints::semaphore_type<_SyncPrimitive, 1> && std::predicate<_Predicate>
	{
		if (_primitive.wait_until(timeout_time, std::forward<_Predicate>(predicate)))
			return _get_state();
		return {};
	}

	void signalize(_Enum state) noexcept
	{
		_state = static_cast<std::underlying_type_t<_Enum>>(state);
		_primitive.signalize();
	}

private:
	_Enum _get_state() const noexcept
	{
		return static_cast<_Enum>(_state.load());
	}

	mutable signal<_SyncPrimitive> _primitive;
	std::atomic<std::underlying_type_t<_Enum>> _state{};
};

} // namespace janecekvit::synchronization
