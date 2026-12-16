/*
Copyright (c) 2018 Vit Janecek. All rights reserved.

async.h
Purpose:	header file of coroutine tasks in the style of async and await: a lazy task for co_await and co_return,
			sync_wait and start to leave the coroutine world, spawn to start a task now and await it later,
			when_all to run tasks together, run_on for a thread pool and cancellation through std::stop_token

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.05 15/10/2024
*/

#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/thread/sync_thread_pool.h"

#include <array>
#include <atomic>
#include <concepts>
#include <coroutine>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace janecekvit::thread::async
{
template <typename _T = void>
class task;

namespace details
{
class task_promise_base
{
	struct final_awaiter
	{
		constexpr bool await_ready() const noexcept
		{
			return false;
		}

		template <typename _Promise>
		std::coroutine_handle<> await_suspend(std::coroutine_handle<_Promise> finished) const noexcept
		{
			return finished.promise()._continuation;
		}

		constexpr void await_resume() const noexcept
		{
		}
	};

public:
	constexpr std::suspend_always initial_suspend() const noexcept
	{
		return {};
	}

	constexpr final_awaiter final_suspend() const noexcept
	{
		return {};
	}

	void set_continuation(std::coroutine_handle<> continuation) noexcept
	{
		_continuation = continuation;
	}

private:
	std::coroutine_handle<> _continuation = std::noop_coroutine();
};

template <typename _T>
class task_promise : public task_promise_base
{
public:
	[[nodiscard]] task<_T> get_return_object() noexcept;

	void unhandled_exception() noexcept
	{
		_result.template emplace<2>(std::current_exception());
	}

	template <typename _Value = _T>
		requires std::constructible_from<_T, _Value>
	void return_value(_Value&& value)
	{
		_result.template emplace<1>(std::forward<_Value>(value));
	}

	[[nodiscard]] _T take_result()
	{
		if (auto* error = std::get_if<2>(&_result))
			std::rethrow_exception(*error);

		return std::move(std::get<1>(_result));
	}

private:
	std::variant<std::monostate, _T, std::exception_ptr> _result;
};

template <>
class task_promise<void> : public task_promise_base
{
public:
	[[nodiscard]] task<void> get_return_object() noexcept;

	void unhandled_exception() noexcept
	{
		_error = std::current_exception();
	}

	constexpr void return_void() const noexcept
	{
	}

	void take_result() const
	{
		if (_error)
			std::rethrow_exception(_error);
	}

private:
	std::exception_ptr _error;
};
} // namespace details

/// <summary>
/// Coroutine that hands its result over with co_return. It starts to run when it is awaited with co_await or passed to sync_wait, start, spawn or when_all.
/// Move-only and awaited once; the awaiting coroutine continues on the thread where the task finished.
/// </summary>
template <typename _T>
class [[nodiscard]] task
{
	class awaiter
	{
	public:
		constexpr explicit awaiter(std::coroutine_handle<details::task_promise<_T>> coroutine) noexcept
			: _coroutine(coroutine)
		{
		}

		constexpr bool await_ready() const noexcept
		{
			return false;
		}

		std::coroutine_handle<> await_suspend(std::coroutine_handle<> awaiting) const noexcept
		{
			_coroutine.promise().set_continuation(awaiting);
			return _coroutine;
		}

		_T await_resume() const
		{
			return _coroutine.promise().take_result();
		}

	private:
		std::coroutine_handle<details::task_promise<_T>> _coroutine;
	};

public:
	using promise_type = details::task_promise<_T>;

	task(task&& other) noexcept
		: _coroutine(std::exchange(other._coroutine, nullptr))
	{
	}

	task& operator=(task&& other) noexcept
	{
		if (this != std::addressof(other))
		{
			_destroy();
			_coroutine = std::exchange(other._coroutine, nullptr);
		}

		return *this;
	}

	task(const task&) = delete;
	task& operator=(const task&) = delete;

	~task()
	{
		_destroy();
	}

	[[nodiscard]] auto operator co_await() && noexcept
	{
		return awaiter{ _coroutine };
	}

private:
	friend promise_type;

	explicit task(std::coroutine_handle<promise_type> coroutine) noexcept
		: _coroutine(coroutine)
	{
	}

	void _destroy() noexcept
	{
		if (_coroutine)
			_coroutine.destroy();
	}

	std::coroutine_handle<promise_type> _coroutine;
};

namespace details
{
template <typename _T>
task<_T> task_promise<_T>::get_return_object() noexcept
{
	return task<_T>{ std::coroutine_handle<task_promise<_T>>::from_promise(*this) };
}

inline task<void> task_promise<void>::get_return_object() noexcept
{
	return task<void>{ std::coroutine_handle<task_promise<void>>::from_promise(*this) };
}

struct detached_coroutine
{
	struct promise_type
	{
		constexpr detached_coroutine get_return_object() const noexcept
		{
			return {};
		}

		constexpr std::suspend_never initial_suspend() const noexcept
		{
			return {};
		}

		constexpr std::suspend_never final_suspend() const noexcept
		{
			return {};
		}

		constexpr void return_void() const noexcept
		{
		}

		[[noreturn]] void unhandled_exception() const noexcept
		{
			std::terminate();
		}
	};
};

template <typename _T, typename _Promise>
detached_coroutine complete_promise(task<_T> awaited, _Promise result)
{
	try
	{
		if constexpr (std::is_void_v<_T>)
		{
			co_await std::move(awaited);
			result.set_value();
		}
		else
		{
			result.set_value(co_await std::move(awaited));
		}
	}
	catch (...)
	{
		result.set_exception(std::current_exception());
	}
}

template <typename _T>
using when_all_value = std::conditional_t<std::is_void_v<_T>, std::monostate, _T>;

template <typename _T>
struct when_all_slot
{
	std::optional<when_all_value<_T>> value;
	std::exception_ptr error;

	void rethrow_error() const
	{
		if (error)
			std::rethrow_exception(error);
	}
};

class when_all_counter
{
	class child_awaiter
	{
	public:
		constexpr explicit child_awaiter(when_all_counter& counter) noexcept
			: _counter(counter)
		{
		}

		constexpr bool await_ready() const noexcept
		{
			return false;
		}

		std::coroutine_handle<> await_suspend(std::coroutine_handle<>) const noexcept
		{
			return _counter.finish_child();
		}

		constexpr void await_resume() const noexcept
		{
		}

	private:
		when_all_counter& _counter;
	};

public:
	constexpr explicit when_all_counter(std::size_t children) noexcept
		: _pending(children + 1)
	{
	}

	constexpr bool await_ready() const noexcept
	{
		return false;
	}

	bool await_suspend(std::coroutine_handle<> awaiting) noexcept
	{
		_awaiting = awaiting;
		return !_release();
	}

	constexpr void await_resume() const noexcept
	{
	}

	[[nodiscard]] constexpr child_awaiter child_finished() noexcept
	{
		return child_awaiter{ *this };
	}

	[[nodiscard]] std::coroutine_handle<> finish_child() noexcept
	{
		if (_release())
			return _awaiting;

		return std::noop_coroutine();
	}

private:
	[[nodiscard]] bool _release() noexcept
	{
		return --_pending == 0;
	}

	std::atomic<std::size_t> _pending;
	std::coroutine_handle<> _awaiting;
};

template <typename _T>
task<> when_all_child(task<_T> awaited, when_all_slot<_T>& slot, when_all_counter& counter)
{
	try
	{
		if constexpr (std::is_void_v<_T>)
		{
			co_await std::move(awaited);
			slot.value.emplace();
		}
		else
		{
			slot.value.emplace(co_await std::move(awaited));
		}
	}
	catch (...)
	{
		slot.error = std::current_exception();
	}

	co_await counter.child_finished();
}

template <typename... _T, std::size_t... _I>
[[nodiscard]] std::array<task<>, sizeof...(_T)> when_all_children(when_all_counter& counter, std::tuple<when_all_slot<_T>...>& slots, std::index_sequence<_I...>, task<_T>&... awaited)
{
	return { when_all_child(std::move(awaited), std::get<_I>(slots), counter)... };
}

inline void start_when_all_child(task<>& child)
{
	std::move(child).operator co_await().await_suspend(std::noop_coroutine()).resume();
}

template <typename _T>
task<std::vector<when_all_slot<_T>>> when_all_slots(std::vector<task<_T>> awaited)
{
	when_all_counter counter(awaited.size());
	std::vector<when_all_slot<_T>> slots(awaited.size());
	std::vector<task<>> children;
	children.reserve(awaited.size());
	for (std::size_t i = 0; i < awaited.size(); ++i)
		children.emplace_back(when_all_child(std::move(awaited[i]), slots[i], counter));

	for (auto& child : children)
		start_when_all_child(child);

	co_await counter;

	for (const auto& slot : slots)
		slot.rethrow_error();

	co_return slots;
}

template <typename _T>
struct spawn_state
{
	when_all_counter counter{ 1 };
	when_all_slot<_T> slot;
};

template <typename _T>
class spawn_promise
{
public:
	explicit spawn_promise(std::shared_ptr<spawn_state<_T>> state) noexcept
		: _state(std::move(state))
	{
	}

	template <typename... _Value>
	void set_value(_Value&&... value)
	{
		_state->slot.value.emplace(std::forward<_Value>(value)...);
		_resume_awaiting();
	}

	void set_exception(std::exception_ptr error)
	{
		_state->slot.error = std::move(error);
		_resume_awaiting();
	}

private:
	void _resume_awaiting() const
	{
		try
		{
			_state->counter.finish_child().resume();
		}
		catch (...)
		{
		}
	}

	std::shared_ptr<spawn_state<_T>> _state;
};
} // namespace details

using thread::operation_canceled;

/// <summary>
/// Result of spawn(): a task that is already running. co_await gives its result once it has finished and rethrows an exception that left it.
/// Move-only and awaited once; when it is discarded, the task keeps running on its own.
/// </summary>
template <typename _T = void>
class [[nodiscard]] spawned_task
{
	class awaiter
	{
	public:
		explicit awaiter(std::shared_ptr<details::spawn_state<_T>> state) noexcept
			: _state(std::move(state))
		{
		}

		constexpr bool await_ready() const noexcept
		{
			return false;
		}

		bool await_suspend(std::coroutine_handle<> awaiting) const noexcept
		{
			return _state->counter.await_suspend(awaiting);
		}

		_T await_resume() const
		{
			_state->slot.rethrow_error();
			if constexpr (!std::is_void_v<_T>)
				return std::move(*_state->slot.value);
		}

	private:
		std::shared_ptr<details::spawn_state<_T>> _state;
	};

public:
	spawned_task(spawned_task&&) noexcept = default;
	spawned_task& operator=(spawned_task&&) noexcept = default;
	spawned_task(const spawned_task&) = delete;
	spawned_task& operator=(const spawned_task&) = delete;
	~spawned_task() = default;

	[[nodiscard]] auto operator co_await() && noexcept
	{
		return awaiter{ std::move(_state) };
	}

private:
	template <typename _Result>
	friend spawned_task<_Result> spawn(task<_Result> awaited);

	explicit spawned_task(std::shared_ptr<details::spawn_state<_T>> state) noexcept
		: _state(std::move(state))
	{
	}

	std::shared_ptr<details::spawn_state<_T>> _state;
};

/// <summary>
/// Starts the task on the calling thread, which runs it up to its first suspension.
/// </summary>
/// <returns>The future of the result; its destructor does not wait for the task.</returns>
template <typename _T>
[[nodiscard]] std::future<_T> start(task<_T> awaited)
{
	std::promise<_T> result;
	auto future = result.get_future();
	details::complete_promise(std::move(awaited), std::move(result));
	return future;
}

/// <summary>
/// Runs the task and blocks the calling thread until it finishes.
/// </summary>
/// <returns>The result of the task; an exception that left the task is rethrown.</returns>
template <typename _T>
_T sync_wait(task<_T> awaited)
{
	return start(std::move(awaited)).get();
}

/// <summary>
/// Starts the task on the calling thread, which runs it up to its first suspension, and hands it back to be awaited later.
/// </summary>
/// <returns>The running task; a coroutine that awaits it before it has finished continues on the thread where it finishes.</returns>
template <typename _T>
[[nodiscard]] spawned_task<_T> spawn(task<_T> awaited)
{
	auto state = std::make_shared<details::spawn_state<_T>>();
	details::complete_promise(std::move(awaited), details::spawn_promise<_T>{ state });
	return spawned_task<_T>{ std::move(state) };
}

/// <summary>
/// Task that starts every given task and finishes when all of them have finished.
/// </summary>
/// <returns>The results in the order of the arguments, std::monostate for a task of void. The first exception in that order is rethrown.</returns>
template <typename... _T>
[[nodiscard]] task<std::tuple<details::when_all_value<_T>...>> when_all(task<_T>... awaited)
{
	details::when_all_counter counter(sizeof...(_T));
	std::tuple<details::when_all_slot<_T>...> slots;
	auto children = details::when_all_children(counter, slots, std::index_sequence_for<_T...>{}, awaited...);
	for (auto& child : children)
		details::start_when_all_child(child);

	co_await counter;

	std::apply([](const auto&... slot)
		{
			(slot.rethrow_error(), ...);
		},
		slots);

	co_return std::apply([](auto&... slot)
		{
			return std::tuple<details::when_all_value<_T>...>{ std::move(*slot.value)... };
		},
		slots);
}

/// <summary>
/// Task that starts every task of the vector and finishes when all of them have finished.
/// </summary>
/// <returns>The results in the order of the vector. The first exception in that order is rethrown.</returns>
template <typename _T>
	requires(!std::is_void_v<_T>)
[[nodiscard]] task<std::vector<_T>> when_all(std::vector<task<_T>> awaited)
{
	auto slots = co_await details::when_all_slots(std::move(awaited));
	std::vector<_T> values;
	values.reserve(slots.size());
	for (auto& slot : slots)
		values.emplace_back(std::move(*slot.value));

	co_return values;
}

[[nodiscard]] inline task<> when_all(std::vector<task<>> awaited)
{
	co_await details::when_all_slots(std::move(awaited));
}

#if defined(JANECEKVIT_HAS_JTHREAD)

/// <summary>
/// Throws operation_canceled when the token was asked to stop.
/// </summary>
inline void throw_if_stop_requested(const std::stop_token& token)
{
	if (token.stop_requested())
		throw operation_canceled{};
}

/// <summary>
/// Task that calls function on a thread of the pool. It throws operation_canceled instead when the token was asked to stop before the call.
/// </summary>
template <std::invocable _F>
[[nodiscard]] task<std::decay_t<std::invoke_result_t<_F>>> run_on(sync_thread_pool& pool, _F function, std::stop_token token = {})
{
	co_await pool.schedule();
	throw_if_stop_requested(token);
	co_return std::invoke(std::move(function));
}

#endif

} // namespace janecekvit::thread::async
