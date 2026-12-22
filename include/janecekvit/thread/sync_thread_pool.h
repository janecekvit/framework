/*
Copyright (c) 2018 Vit Janecek. All rights reserved.

sync_thread_pool.h
Purpose:	header file of static thread pool class

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.05 15/10/2024
*/

#pragma once

#include "janecekvit/compatibility/compiler_support.h"

#include <condition_variable>
#include <coroutine>
#include <exception>
#include <functional>
#include <future>
#include <list>
#include <memory>
#include <mutex>
#include <queue>
#include <ranges>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>

namespace janecekvit::thread
{
namespace details
{
inline void resume_contained(std::coroutine_handle<> awaiting)
{
	try
	{
		awaiting.resume();
	}
	catch (...)
	{
	}
}
} // namespace details

/// <summary>
/// Thrown where a task finds that its std::stop_token was asked to stop, and where a coroutine was dropped from the queue of a thread pool.
/// </summary>
class operation_canceled : public std::exception
{
public:
	[[nodiscard]] const char* what() const noexcept override
	{
		return "operation canceled";
	}
};

#if defined(JANECEKVIT_HAS_JTHREAD)

/// <summary>
/// Fixed-size thread pool that runs queued tasks; its destructor runs every queued task first, clear() drops them.
/// An exception thrown by a task from add_task is caught and discarded; add_waitable_task stores it in the returned future.
/// </summary>
class sync_thread_pool
{
public:
#ifdef __cpp_lib_move_only_function
	using task = std::move_only_function<void()>;
#else

	class move_only_function
	{
		struct callable_base
		{
			callable_base() = default;
			virtual ~callable_base() = default;
			callable_base(const callable_base&) = delete;
			callable_base(callable_base&&) = delete;
			callable_base& operator=(const callable_base&) = delete;
			callable_base& operator=(callable_base&&) = delete;

			virtual void operator()() = 0;
		};

		template <typename _Fn>
		struct callable : callable_base
		{
			template <typename _Fwd>
			explicit callable(_Fwd&& function)
				: _function(std::forward<_Fwd>(function))
			{
			}

			void operator()() override
			{
				_function();
			}

		private:
			_Fn _function;
		};

	public:
		move_only_function() = default;
		virtual ~move_only_function() = default;

		template <typename _F>
			requires(!std::is_same_v<std::remove_cvref_t<_F>, move_only_function>) && std::is_invocable_v<std::decay_t<_F>&>
		move_only_function(_F&& function)
			: _function(std::make_unique<callable<std::decay_t<_F>>>(std::forward<_F>(function)))
		{
		}

		move_only_function(move_only_function&& other) noexcept
			: _function(std::move(other._function))
		{
		}

		move_only_function& operator=(move_only_function&& other) noexcept
		{
			if (this != &other)
				_function = std::move(other._function);
			return *this;
		}

		move_only_function(const move_only_function&) = delete;
		move_only_function& operator=(const move_only_function&) = delete;

		void operator()()
		{
			if (_function)
				_function->operator()();
		}

		explicit operator bool() const noexcept
		{
			return _function != nullptr;
		}

	private:
		std::unique_ptr<callable_base> _function;
	};

	using task = move_only_function;
#endif // __cpp_lib_move_only_function

	/// <summary>
	/// Result of schedule(): co_await on it continues the awaiting coroutine on a thread of the pool.
	/// When clear() drops the coroutine from the queue, co_await throws operation_canceled on the thread that called clear().
	/// </summary>
	class schedule_awaiter : public std::suspend_always
	{
		class resumption
		{
		public:
			constexpr explicit resumption(schedule_awaiter& awaiter) noexcept
				: _awaiter(std::addressof(awaiter))
			{
			}

			constexpr resumption(resumption&& other) noexcept
				: _awaiter(std::exchange(other._awaiter, nullptr))
			{
			}

			resumption(const resumption&) = delete;
			resumption& operator=(const resumption&) = delete;
			resumption& operator=(resumption&&) = delete;

			~resumption()
			{
				if (_awaiter == nullptr || !_awaiter->_queued)
					return;

				_awaiter->_dropped = true;
				details::resume_contained(_awaiter->_awaiting);
			}

			void operator()()
			{
				details::resume_contained(std::exchange(_awaiter, nullptr)->_awaiting);
			}

		private:
			schedule_awaiter* _awaiter;
		};

	public:
		constexpr explicit schedule_awaiter(sync_thread_pool& pool) noexcept
			: _pool(pool)
		{
		}

		void await_suspend(std::coroutine_handle<> awaiting)
		{
			_awaiting = awaiting;
			_queued = false;
			_dropped = false;

			std::scoped_lock lock(_pool._mutex);
			_pool._tasks.emplace(resumption{ *this });
			_queued = true;
			_pool._condition.notify_one();
		}

		constexpr void await_resume() const
		{
			if (_dropped)
				throw operation_canceled{};
		}

	private:
		sync_thread_pool& _pool;
		std::coroutine_handle<> _awaiting;
		bool _queued = false;
		bool _dropped = false;
	};

public:
	explicit sync_thread_pool(size_t size)
		: _workers(_add_workers(_require_workers(size)))
	{
	}

	sync_thread_pool(const sync_thread_pool&) = delete;
	sync_thread_pool(sync_thread_pool&&) = delete;
	sync_thread_pool& operator=(const sync_thread_pool&) = delete;
	sync_thread_pool& operator=(sync_thread_pool&&) = delete;

public:
	virtual ~sync_thread_pool()
	{
		std::unique_lock lock(_mutex);
		_all_finished.wait(lock, [this]()
			{
				return _tasks.empty() && _running_tasks == 0;
			});
	}

	template <typename _Fn>
		requires std::is_invocable_v<std::decay_t<_Fn>&> && std::constructible_from<std::decay_t<_Fn>, _Fn>
	void add_task(_Fn&& fn)
	{
		std::scoped_lock lock(_mutex);
		_tasks.emplace([function = std::forward<_Fn>(fn)]() mutable
			{
				try
				{
					std::invoke(function);
				}
				catch (...)
				{
				}
			});
		_condition.notify_one();
	}

	template <class _R>
	void add_task(std::packaged_task<_R()>&& fn)
	{
		if (!fn.valid())
			throw std::future_error(std::future_errc::no_state);

		std::scoped_lock lock(_mutex);
		_tasks.emplace(std::move(fn));
		_condition.notify_one();
	}

	template <typename _Fn>
		requires std::is_invocable_v<std::decay_t<_Fn>&> && std::constructible_from<std::decay_t<_Fn>, _Fn>
	[[nodiscard]] auto add_waitable_task(_Fn&& fn)
	{
		return add_waitable_task(std::packaged_task<std::invoke_result_t<std::decay_t<_Fn>&>()>(std::forward<_Fn>(fn)));
	}

	template <class _R>
	[[nodiscard]] std::future<_R> add_waitable_task(std::packaged_task<_R()>&& fn)
	{
		std::scoped_lock lock(_mutex);
		auto future = fn.get_future();
		_tasks.emplace(std::move(fn));
		_condition.notify_one();
		return future;
	}

	[[nodiscard]] constexpr schedule_awaiter schedule() noexcept
	{
		return schedule_awaiter{ *this };
	}

	/// <returns>The number of queued tasks that no worker has taken yet.</returns>
	[[nodiscard]] size_t size() const
	{
		std::scoped_lock lock(_mutex);
		return _tasks.size();
	}

	/// <summary>
	/// Drops the queued tasks that no worker has taken yet. The future of a dropped waitable task throws std::future_error.
	/// A coroutine that waited there after co_await schedule() continues on the calling thread, where co_await throws operation_canceled.
	/// </summary>
	void clear()
	{
		std::queue<task> dropped;
		std::scoped_lock lock(_mutex);
		dropped.swap(_tasks);
	}

	[[nodiscard]] size_t pool_size() const noexcept
	{
		return _workers.size();
	}

protected:
	void _work(std::stop_token token)
	{
		const std::stop_callback wake_on_stop(token, [this]()
			{
				std::scoped_lock lock(_mutex);
				_condition.notify_all();
			});

		for (;;)
		{
			std::unique_lock lock(_mutex);
			_condition.wait(lock, [this, &token]()
				{
					return !_tasks.empty() || token.stop_requested();
				});

			if (token.stop_requested() && _tasks.empty())
				return;

			auto current_task = std::move(_tasks.front());
			_tasks.pop();
			++_running_tasks;
			lock.unlock();

			current_task();
			current_task = {};

			lock.lock();
			if (--_running_tasks == 0 && _tasks.empty())
				_all_finished.notify_all();
		}
	}

	std::list<std::jthread> _add_workers(size_t count)
	{
		std::list<std::jthread> workers;
		for (size_t i = 0; i < count; i++)
			workers.emplace_back([this](std::stop_token token)
				{
					_work(token);
				});

		return workers;
	}

private:
	static size_t _require_workers(size_t size)
	{
		if (size == 0)
			throw std::invalid_argument("sync_thread_pool: a pool without workers runs no task");

		return size;
	}

	mutable std::mutex _mutex;
	std::condition_variable _condition;
	std::condition_variable _all_finished;
	std::queue<task> _tasks;
	size_t _running_tasks = 0;
	std::list<std::jthread> _workers;
};

#endif

} // namespace janecekvit::thread
