/*
Copyright (c) 2018 Vit Janecek. All rights reserved.

async.h
Purpose:	header file of coroutine tasks in the style of async and await: a lazy task for co_await and co_return,
			sync_wait and start to leave the coroutine world, spawn to start a task now and await it later,
			completion_source for a task that a callback finishes, when_all to run tasks together,
			run to call a function on a thread of std::async or of a thread pool and cancellation through std::stop_token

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
#include <condition_variable>
#include <coroutine>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <list>
#include <memory>
#include <mutex>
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

template <typename _T = void>
class spawned_task;

template <typename _T = void>
class completion_source;

namespace details
{
template <typename _Task>
struct task_result;

template <typename _T>
struct task_result<task<_T>>
{
	using type = _T;
};

template <typename _T>
struct task_result<spawned_task<_T>>
{
	using type = _T;
};

template <typename _Task>
using task_result_t = typename task_result<_Task>::type;

template <typename _Task>
concept lazy_or_running_task = requires { typename task_result<_Task>::type; };

class task_promise_base
{
	struct final_awaiter : std::suspend_always
	{
		template <typename _Promise>
		std::coroutine_handle<> await_suspend(std::coroutine_handle<_Promise> finished) const noexcept
		{
			return finished.promise()._continuation;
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
	static_assert(!std::is_reference_v<_T>, "task gives no reference: return a pointer or std::reference_wrapper");

	class awaiter : public std::suspend_always
	{
	public:
		constexpr explicit awaiter(details::task_promise<_T>& promise) noexcept
			: _promise(promise)
		{
		}

		std::coroutine_handle<> await_suspend(std::coroutine_handle<> awaiting) const noexcept
		{
			_promise.set_continuation(awaiting);
			return std::coroutine_handle<details::task_promise<_T>>::from_promise(_promise);
		}

		_T await_resume() const
		{
			return _promise.take_result();
		}

	private:
		details::task_promise<_T>& _promise;
	};

	struct frame_deleter
	{
		void operator()(details::task_promise<_T>* promise) const noexcept
		{
			std::coroutine_handle<details::task_promise<_T>>::from_promise(*promise).destroy();
		}
	};

public:
	using promise_type = details::task_promise<_T>;

	[[nodiscard]] auto operator co_await() && noexcept
	{
		return awaiter{ *_promise };
	}

private:
	friend promise_type;

	explicit task(promise_type& promise) noexcept
		: _promise(std::addressof(promise))
	{
	}

	std::unique_ptr<promise_type, frame_deleter> _promise;
};

namespace details
{
template <typename _T>
task<_T> task_promise<_T>::get_return_object() noexcept
{
	return task<_T>{ *this };
}

inline task<void> task_promise<void>::get_return_object() noexcept
{
	return task<void>{ *this };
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

template <lazy_or_running_task _Task, typename _Promise>
detached_coroutine complete_promise(_Task awaited, _Promise result)
{
	std::exception_ptr error;
	try
	{
		if constexpr (std::is_void_v<task_result_t<_Task>>)
		{
			co_await _Task{ std::move(awaited) };
			result.set_value();
		}
		else
		{
			auto value = co_await _Task{ std::move(awaited) };
			result.set_value(std::move(value));
		}
	}
	catch (...)
	{
		error = std::current_exception();
	}

	if (error)
		result.set_exception(std::move(error));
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

class when_all_counter : public std::suspend_always
{
public:
	class child_awaiter : public std::suspend_always
	{
	public:
		constexpr explicit child_awaiter(when_all_counter& counter) noexcept
			: _counter(counter)
		{
		}

		std::coroutine_handle<> await_suspend(std::coroutine_handle<>) const noexcept
		{
			return _counter.finish_child();
		}

	private:
		when_all_counter& _counter;
	};

	constexpr explicit when_all_counter(std::size_t children) noexcept
		: _pending(children + 1)
	{
	}

	bool await_suspend(std::coroutine_handle<> awaiting) noexcept
	{
		_awaiting = awaiting;
		return !_release();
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

template <lazy_or_running_task _Task>
task<> when_all_child(_Task awaited, when_all_slot<task_result_t<_Task>>& slot, when_all_counter& counter)
{
	try
	{
		if constexpr (std::is_void_v<task_result_t<_Task>>)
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

	co_await when_all_counter::child_awaiter{ counter };
}

inline void start_when_all_child(task<>& child)
{
	std::move(child).operator co_await().await_suspend(std::noop_coroutine()).resume();
}

template <lazy_or_running_task _Task>
task<std::vector<when_all_slot<task_result_t<_Task>>>> when_all_slots(std::vector<_Task> awaited)
{
	when_all_counter counter(awaited.size());
	std::vector<when_all_slot<task_result_t<_Task>>> slots(awaited.size());
	std::vector<task<>> children;
	children.reserve(awaited.size());
	for (std::size_t i = 0; i < awaited.size(); ++i)
		children.emplace_back(details::when_all_child(std::move(awaited[i]), slots[i], counter));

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
		thread::details::resume_contained(_state->counter.finish_child());
	}

	std::shared_ptr<spawn_state<_T>> _state;
};

class async_threads
{
	class schedule_awaiter : public std::suspend_always
	{
	public:
		constexpr explicit schedule_awaiter(async_threads& threads) noexcept
			: _threads(threads)
		{
		}

		void await_suspend(std::coroutine_handle<> awaiting) const
		{
			async_threads& threads = _threads;
			std::scoped_lock lock(threads._mutex);
			const auto own = threads._running.emplace(threads._running.end());
			try
			{
				*own = std::async(std::launch::async, [&threads, own, awaiting]()
					{
						thread::details::resume_contained(awaiting);

						std::future<void> previous;
						std::scoped_lock retire_lock(threads._mutex);
						previous = std::exchange(threads._retired, std::move(*own));
						threads._running.erase(own);
						threads._all_retired.notify_all();
					});
			}
			catch (...)
			{
				threads._running.erase(own);
				throw;
			}
		}

	private:
		async_threads& _threads;
	};

public:
	async_threads() = default;
	async_threads(const async_threads&) = delete;
	async_threads& operator=(const async_threads&) = delete;
	async_threads(async_threads&&) = delete;
	async_threads& operator=(async_threads&&) = delete;

	~async_threads()
	{
		std::unique_lock lock(_mutex);
		_all_retired.wait(lock, [this]()
			{
				return _running.empty();
			});
	}

	[[nodiscard]] static async_threads& shared()
	{
		static async_threads threads;
		return threads;
	}

	[[nodiscard]] constexpr schedule_awaiter schedule() noexcept
	{
		return schedule_awaiter{ *this };
	}

private:
	std::mutex _mutex;
	std::condition_variable _all_retired;
	std::list<std::future<void>> _running;
	std::future<void> _retired;
};

template <typename _Result>
struct call_result
{
	using type = _Result;
};

template <lazy_or_running_task _Task>
struct call_result<_Task>
{
	using type = task_result_t<_Task>;
};

template <typename _F, typename... _Args>
using call_result_t = typename call_result<std::decay_t<std::invoke_result_t<_F, _Args...>>>::type;

template <typename _F, typename... _Args>
concept runnable = std::invocable<_F, _Args...> && (std::is_void_v<std::invoke_result_t<_F, _Args...>> || std::constructible_from<std::decay_t<std::invoke_result_t<_F, _Args...>>, std::invoke_result_t<_F, _Args...>>);

template <typename _Scheduler, typename _F, typename... _Args>
	requires runnable<_F, _Args...>
task<call_result_t<_F, _Args...>> call_on(_Scheduler& scheduler, _F function, _Args... arguments)
{
	co_await scheduler.schedule();
	if constexpr (lazy_or_running_task<std::decay_t<std::invoke_result_t<_F, _Args...>>>)
		co_return co_await std::invoke(std::move(function), std::move(arguments)...);
	else
		co_return std::invoke(std::move(function), std::move(arguments)...);
}
} // namespace details

using thread::operation_canceled;

/// <summary>
/// Result of spawn(), run() and completion_source::get_task(): a task that is already running. co_await gives its result once it has finished and rethrows an exception that left it.
/// Move-only and awaited once; when it is discarded, the task keeps running on its own and its exception is lost.
/// </summary>
template <typename _T>
class [[nodiscard]] spawned_task
{
	class awaiter : public std::suspend_always
	{
	public:
		explicit awaiter(std::shared_ptr<details::spawn_state<_T>> state) noexcept
			: _state(std::move(state))
		{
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

	friend completion_source<_T>;

	explicit spawned_task(std::shared_ptr<details::spawn_state<_T>> state) noexcept
		: _state(std::move(state))
	{
	}

	std::shared_ptr<details::spawn_state<_T>> _state;
};

/// <summary>
/// Source of a task that a callback or another thread finishes, the way TaskCompletionSource does in C#. Copies finish the same task and the first result wins.
/// When the last copy is destroyed without a result, the co_await of the task throws operation_canceled.
/// </summary>
template <typename _T>
class completion_source
{
	static_assert(!std::is_reference_v<_T>, "completion_source takes no reference: pass a pointer or std::reference_wrapper");

	struct shared_result
	{
		~shared_result()
		{
			if (!finished)
				details::spawn_promise<_T>{ state }.set_exception(std::make_exception_ptr(operation_canceled{}));
		}

		std::mutex mutex;
		bool finished = false;
		std::atomic<bool> task_given{ false };
		std::shared_ptr<details::spawn_state<_T>> state = std::make_shared<details::spawn_state<_T>>();
	};

public:
	/// <summary>
	/// Gives the task that the source finishes, once for the source and all its copies; another call throws std::future_error.
	/// </summary>
	[[nodiscard]] spawned_task<_T> get_task() const
	{
		auto& shared = _get_shared();
		if (shared.task_given.exchange(true))
			throw std::future_error(std::future_errc::future_already_retrieved);

		return spawned_task<_T>{ shared.state };
	}

	/// <summary>
	/// Finishes the task with a value built from the arguments, from no argument for a task of void.
	/// A coroutine that awaits the task continues inside this call, so hold no lock around it.
	/// </summary>
	/// <returns>False when the task already has a result, which stays.</returns>
	template <typename... _Value>
		requires std::constructible_from<details::when_all_value<_T>, _Value...> && std::move_constructible<details::when_all_value<_T>>
	bool set_value(_Value&&... value)
	{
		return _finish([&](details::when_all_slot<_T>& slot)
			{
				slot.value.emplace(std::forward<_Value>(value)...);
			});
	}

	/// <summary>
	/// Finishes the task with an exception, which its co_await rethrows. A coroutine that awaits the task continues inside this call.
	/// </summary>
	/// <returns>False when the task already has a result, which stays.</returns>
	bool set_exception(std::exception_ptr error)
	{
		return _finish([&](details::when_all_slot<_T>& slot)
			{
				slot.error = std::move(error);
			});
	}

private:
	template <typename _Store>
		requires std::invocable<_Store&, details::when_all_slot<_T>&>
	bool _finish(_Store&& store) const
	{
		auto& shared = _get_shared();
		{
			std::scoped_lock lock(shared.mutex);
			if (shared.finished)
				return false;

			store(shared.state->slot);
			shared.finished = true;
		}

		thread::details::resume_contained(shared.state->counter.finish_child());
		return true;
	}

	[[nodiscard]] shared_result& _get_shared() const
	{
		if (!_shared)
			throw std::future_error(std::future_errc::no_state);

		return *_shared;
	}

	std::shared_ptr<shared_result> _shared = std::make_shared<shared_result>();
};

/// <summary>
/// Starts the task on the calling thread, which runs it up to its first suspension.
/// </summary>
/// <returns>The future of the result; its destructor does not wait for the task.</returns>
template <details::lazy_or_running_task _Task>
[[nodiscard]] std::future<std::remove_cv_t<details::task_result_t<_Task>>> start(_Task awaited)
{
	std::promise<std::remove_cv_t<details::task_result_t<_Task>>> result;
	auto future = result.get_future();
	details::complete_promise(std::move(awaited), std::move(result));
	return future;
}

/// <summary>
/// Runs the task and blocks the calling thread until it finishes.
/// </summary>
/// <returns>The result of the task; an exception that left the task is rethrown.</returns>
template <details::lazy_or_running_task _Task>
std::remove_cv_t<details::task_result_t<_Task>> sync_wait(_Task awaited)
{
	return async::start(std::move(awaited)).get();
}

/// <summary>
/// Starts the task on the calling thread, which runs it up to its first suspension, and hands it back to be awaited later.
/// For a task that waits without holding a thread, such as for a network; a function that computes or blocks belongs in run().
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
template <details::lazy_or_running_task... _Task>
[[nodiscard]] task<std::tuple<details::when_all_value<details::task_result_t<_Task>>...>> when_all(_Task... awaited)
{
	details::when_all_counter counter(sizeof...(_Task));
	std::tuple<details::when_all_slot<details::task_result_t<_Task>>...> slots;
	auto children = std::apply([&](auto&... slot)
		{
			return std::array<task<>, sizeof...(_Task)>{ details::when_all_child(std::move(awaited), slot, counter)... };
		},
		slots);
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
			return std::tuple<details::when_all_value<details::task_result_t<_Task>>...>{ std::move(*slot.value)... };
		},
		slots);
}

/// <summary>
/// Task that starts every task of the vector and finishes when all of them have finished.
/// </summary>
/// <returns>The results in the order of the vector. The first exception in that order is rethrown.</returns>
template <details::lazy_or_running_task _Task>
	requires(!std::is_void_v<details::task_result_t<_Task>>)
[[nodiscard]] task<std::vector<details::task_result_t<_Task>>> when_all(std::vector<_Task> awaited)
{
	auto slots = co_await details::when_all_slots(std::move(awaited));
	std::vector<details::task_result_t<_Task>> values;
	values.reserve(slots.size());
	for (auto& slot : slots)
		values.emplace_back(std::move(*slot.value));

	co_return values;
}

template <details::lazy_or_running_task _Task>
	requires std::is_void_v<details::task_result_t<_Task>>
[[nodiscard]] task<> when_all(std::vector<_Task> awaited)
{
	co_await details::when_all_slots(std::move(awaited));
}

/// <summary>
/// Starts to call function with copies of the arguments at once on a thread started through std::async, the way Task.Run does in C#.
/// A task that function returns, as a lambda that is a coroutine does, runs as part of the call. The program waits at its end for every thread started this way.
/// </summary>
/// <returns>The running call; its co_await also rethrows std::system_error when no thread could be started.</returns>
template <typename _F, typename... _Args>
	requires details::runnable<_F, _Args...>
[[nodiscard]] spawned_task<details::call_result_t<_F, _Args...>> run(_F function, _Args... arguments)
{
	return async::spawn(details::call_on(details::async_threads::shared(), std::move(function), std::move(arguments)...));
}

#if defined(JANECEKVIT_HAS_JTHREAD)

namespace details
{
template <runnable _F>
[[nodiscard]] auto call_unless_stopped(_F function, std::stop_token token)
{
	return [function = std::move(function), token = std::move(token)]() mutable
	{
		if (token.stop_requested())
			throw operation_canceled{};

		return std::invoke(std::move(function));
	};
}
} // namespace details

/// <summary>
/// Starts to call function at once on a thread started through std::async.
/// </summary>
/// <returns>The running call; its co_await throws operation_canceled when the token was asked to stop before the call.</returns>
template <details::runnable _F>
[[nodiscard]] spawned_task<details::call_result_t<_F>> run(_F function, std::stop_token token)
{
	return async::run(details::call_unless_stopped(std::move(function), std::move(token)));
}

/// <summary>
/// Queues function with copies of the arguments at once for a thread of the pool. A task that function returns runs as part of the call.
/// </summary>
/// <returns>The queued or running call; its co_await throws operation_canceled when clear() dropped it from the queue.</returns>
template <typename _F, typename... _Args>
	requires details::runnable<_F, _Args...>
[[nodiscard]] spawned_task<details::call_result_t<_F, _Args...>> run(sync_thread_pool& pool, _F function, _Args... arguments)
{
	return async::spawn(details::call_on(pool, std::move(function), std::move(arguments)...));
}

/// <summary>
/// Queues function at once for a thread of the pool.
/// </summary>
/// <returns>The queued or running call; its co_await throws operation_canceled when the token was asked to stop before the call or clear() dropped it from the queue.</returns>
template <details::runnable _F>
[[nodiscard]] spawned_task<details::call_result_t<_F>> run(sync_thread_pool& pool, _F function, std::stop_token token)
{
	return async::run(pool, details::call_unless_stopped(std::move(function), std::move(token)));
}

#endif

} // namespace janecekvit::thread::async
