#pragma once

#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/conversions.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include <chrono>
#include <format>
#include <optional>
#include <source_location>
#include <thread>

namespace janecekvit::tracing
{

/// <summary>
/// Formatted trace message with its priority, the calling thread and the call site.
/// </summary>
template <constraints::format_outout _FmtOutput, constraints::enum_type _Enum, constraints::format_view _Fmt, class... _Args>
class trace_event
{
public:
	trace_event(_Enum priority, _Fmt&& format, _Args&&... args, std::source_location location = std::source_location::current(), std::thread::id thread = std::this_thread::get_id())
		: _priority(priority)
		, _thread(thread)
		, _location(location)
	{
		try
		{
			if constexpr (constraints::format_wstring_view<_FmtOutput>)
				_data = std::vformat(format, std::make_wformat_args(args...));
			else
				_data = std::vformat(format, std::make_format_args(args...));
		}
		catch (const std::exception& format_error)
		{
			using namespace std::string_literals;
			const std::vector<std::string> indexes = { std::type_index(typeid(_Args)).name()... };
			auto&& indexSerialized = utility::conversions::to_string<std::string>(indexes);

			if constexpr (constraints::format_wstring_view<_FmtOutput>)
			{
				_data += L"Unexpected exception: ";
				_data += utility::conversions::to_wstring(format_error.what());
				_data += L"\nType arguments: ";
				_data += utility::conversions::to_wstring(indexSerialized);
			}
			else
			{
				_data += "Unexpected exception: ";
				_data += format_error.what();
				_data += "\nType arguments: ";
				_data += indexSerialized;
			}
		}
	}

	virtual ~trace_event() = default;

	constexpr operator _Enum() const noexcept
	{
		return _priority;
	}

	operator const std::thread::id&() const& noexcept
	{
		return _thread;
	}

	operator std::thread::id() && noexcept
	{
		return _thread;
	}

	operator const std::source_location&() const& noexcept
	{
		return _location;
	}

	operator std::source_location() && noexcept
	{
		return _location;
	}

	constexpr operator const _FmtOutput&() const& noexcept
	{
		return _data;
	}

	constexpr operator _FmtOutput&&() && noexcept
	{
		return std::move(_data);
	}

private:
	_Enum _priority;
	std::thread::id _thread;
	std::source_location _location;
	_FmtOutput _data;
};

/// <summary>
/// Deduces a std::string trace_event from a narrow format string.
/// </summary>
template <constraints::enum_type _Enum, constraints::format_view _Fmt, class... _Args>
	requires constraints::format_string_view<_Fmt>
trace_event(_Enum, _Fmt&&, _Args&&...)
	-> trace_event<std::string, _Enum, _Fmt, _Args...>;

/// <summary>
/// Deduces a std::wstring trace_event from a wide format string.
/// </summary>
template <constraints::enum_type _Enum, constraints::format_view _Fmt, class... _Args>
	requires constraints::format_wstring_view<_Fmt>
trace_event(_Enum, _Fmt&&, _Args&&...)
	-> trace_event<std::wstring, _Enum, _Fmt, _Args...>;

/// <summary>
/// Thread-safe queue of trace events; consumers take them in the order they were created.
/// </summary>
template <constraints::format_outout _Data, constraints::enum_type _Enum>
class trace
{
public:
	/// <summary>
	/// Trace event returned by get_next_trace, get_next_trace_wait and get_next_trace_wait_for.
	/// </summary>
	class event
	{
	public:
		template <constraints::format_view _Fmt, class... _Args>
		event(trace_event<_Data, _Enum, _Fmt, _Args...>&& source_event)
			: _priority(source_event)
			, _thread(source_event)
			, _location(source_event)
			, _data(source_event)
		{
		}

		constexpr _Enum priority() const noexcept
		{
			return _priority;
		}

		const std::thread::id& thread_id() const& noexcept
		{
			return _thread;
		}

		const std::source_location& source_location() const& noexcept
		{
			return _location;
		}

		const _Data& data() const& noexcept
		{
			return _data;
		}

		constexpr operator _Enum() const noexcept
		{
			return _priority;
		}

		operator const std::thread::id&() const& noexcept
		{
			return _thread;
		}

		operator std::thread::id&&() && noexcept
		{
			return std::move(_thread);
		}

		operator const std::source_location&() const& noexcept
		{
			return _location;
		}

		operator std::source_location&&() && noexcept
		{
			return std::move(_location);
		}

		operator const _Data&() const& noexcept
		{
			return _data;
		}

		explicit operator _Data&&() && noexcept
		{
			return std::move(_data);
		}

	private:
		_Enum _priority;
		std::thread::id _thread;
		std::source_location _location;
		_Data _data;
	};

	virtual ~trace() = default;

	template <constraints::format_view _Fmt, class... _Args>
	void create(trace_event<_Data, _Enum, _Fmt, _Args...>&& value)
	{
		_process(event(std::move(value)));
	}

	[[nodiscard]] virtual std::optional<event> get_next_trace()
	{
		auto&& scope = _traceQueue.exclusive();
		if (scope->empty())
			return std::nullopt;

		return _pop_front(scope);
	}

	[[nodiscard]] virtual event get_next_trace_wait()
	{
		auto&& scope = _traceQueue.exclusive();
		scope.wait(_event, [&]
			{
				return !scope->empty();
			});

		return _pop_front(scope);
	}

	template <class _Rep, class _Period>
	[[nodiscard]] std::optional<event> get_next_trace_wait_for(const std::chrono::duration<_Rep, _Period>& timeout)
	{
		auto&& scope = _traceQueue.exclusive();

		if (!scope.wait_for(_event, timeout, [&]
				{
					return !scope->empty();
				}))
			return std::nullopt;

		return _pop_front(scope);
	}

	[[nodiscard]] virtual size_t size() const
	{
		return _traceQueue.exclusive()->size();
	}

	virtual void flush()
	{
		_traceQueue.exclusive()->clear();
	}

protected:
	virtual void _process(event&& new_event)
	{
		_traceQueue.exclusive()->emplace_back(std::move(new_event));
		_event.notify_one();
	}

	template <class _Scope>
	static event _pop_front(_Scope& scope)
	{
		auto front_event = std::move(scope->front());
		scope->pop_front();
		return front_event;
	}

protected:
	std::condition_variable_any _event;
	mutable synchronization::concurrent::deque<event> _traceQueue;
};

} // namespace janecekvit::tracing

#else
#warning "Tracing module requires std::format support (macOS 13.3+, GCC 14+, MSVC 2022+)"
#endif
