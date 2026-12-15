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
#include <functional>
#include <future>
#include <list>
#include <mutex>
#include <queue>
#include <ranges>
#include <stdexcept>
#include <thread>

namespace janecekvit::thread
{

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
			explicit callable(_Fn&& function)
				: _function(std::move(function))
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
		move_only_function(_F&& function)
			: _function(std::make_unique<callable<_F>>(std::move(function)))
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
	/// </summary>
	class schedule_awaiter
	{
	public:
		constexpr explicit schedule_awaiter(sync_thread_pool& pool) noexcept
			: _pool(pool)
		{
		}

		constexpr bool await_ready() const noexcept
		{
			return false;
		}

		void await_suspend(std::coroutine_handle<> awaiting) const
		{
			_pool.add_task([awaiting]()
				{
					awaiting.resume();
				});
		}

		constexpr void await_resume() const noexcept
		{
		}

	private:
		sync_thread_pool& _pool;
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
		{
			std::scoped_lock lock(_mutex);
			for (auto& worker : _workers)
				worker.request_stop();
		}

		_condition.notify_all();
	}

	template <typename _Fn>
		requires std::is_invocable_v<_Fn>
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

	void add_task(std::packaged_task<void()>&& fn)
	{
		std::scoped_lock lock(_mutex);
		_tasks.emplace(std::move(fn));
		_condition.notify_one();
	}

	template <typename _Fn>
		requires std::is_invocable_v<_Fn>
	[[nodiscard]] auto add_waitable_task(_Fn&& fn)
	{
		return add_waitable_task(std::packaged_task<std::invoke_result_t<_Fn>()>(std::forward<_Fn>(fn)));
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
			lock.unlock();

			current_task();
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
	std::queue<task> _tasks;
	std::list<std::jthread> _workers;
};

#endif

} // namespace janecekvit::thread
