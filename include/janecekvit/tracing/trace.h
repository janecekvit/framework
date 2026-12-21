#pragma once

#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/utility/conversions.h"

#if defined(JANECEKVIT_HAS_STD_FORMAT)

#include <atomic>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <source_location>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

namespace janecekvit::tracing
{

/// <summary>
/// Severity of a trace line in the order of syslog, from the most to the least important. A custom level takes a gap
/// between the values or a value beyond debug, for example static_cast<level>(225) for a verbose level.
/// </summary>
enum class level : std::uint8_t
{
	emergency = 0,
	alert = 25,
	critical = 50,
	error = 75,
	warning = 100,
	notice = 125,
	info = 150,
	debug = 200
};

/// <summary>
/// Severity of syslog, 0 for emergency to 7 for debug.
/// </summary>
enum class syslog_severity : std::uint8_t
{
	emergency = 0,
	alert = 1,
	critical = 2,
	error = 3,
	warning = 4,
	notice = 5,
	info = 6,
	debug = 7
};

/// <summary>
/// Maps a level to a syslog severity; a custom level maps like the next less important named level, one beyond debug to debug.
/// </summary>
[[nodiscard]] constexpr syslog_severity to_syslog_severity(level line_level) noexcept
{
	if (line_level <= level::emergency)
		return syslog_severity::emergency;
	if (line_level <= level::alert)
		return syslog_severity::alert;
	if (line_level <= level::critical)
		return syslog_severity::critical;
	if (line_level <= level::error)
		return syslog_severity::error;
	if (line_level <= level::warning)
		return syslog_severity::warning;
	if (line_level <= level::notice)
		return syslog_severity::notice;
	if (line_level <= level::info)
		return syslog_severity::info;
	return syslog_severity::debug;
}

template <constraints::format_output _Data = std::wstring>
class trace;

namespace details
{
template <class _T, class _Char>
concept lazy_argument = !constraints::has_formatter<_T, _Char> && std::invocable<_T&>;

template <class _T, class _Char>
concept passed_without_cost = std::is_lvalue_reference_v<_T> || lazy_argument<std::remove_reference_t<_T>, _Char> || std::is_trivially_copyable_v<std::remove_cvref_t<_T>>;

template <class _T, class _Char>
struct produced_value
{
	using type = std::remove_cvref_t<_T>;
};

template <class _T, class _Char>
	requires lazy_argument<_T, _Char>
struct produced_value<_T, _Char>
{
	using type = std::remove_cvref_t<std::invoke_result_t<_T&>>;
};

// Must stay a nested ::type: a deduced context here would stop a string literal from converting to trace_format.
template <class _Char, class _Arg>
using argument_value_t = typename produced_value<std::remove_reference_t<_Arg>, _Char>::type;

template <class _Char, class... _Args>
concept line_arguments = (constraints::has_formatter<argument_value_t<_Char, _Args>, _Char> && ...) && (passed_without_cost<_Args, _Char> && ...);

template <class _Char, class _T>
decltype(auto) resolve(_T& argument)
{
	if constexpr (lazy_argument<_T, _Char>)
		return std::invoke(argument);
	else
		return (argument);
}

template <class _Char, class... _Args>
struct trace_format
{
	// Implicit on purpose: a string literal converts to it at the call site, as to std::format_string.
	template <class _Text>
		requires std::convertible_to<const _Text&, std::basic_string_view<_Char>>
	consteval trace_format(const _Text& text, std::source_location call_site = std::source_location::current())
		: format(text)
		, location(call_site)
	{
	}

	std::basic_format_string<_Char, _Args...> format;
	std::source_location location;
};

template <class _Data, class... _Values>
_Data vformat_line(std::basic_string_view<typename _Data::value_type> format, _Values&... values)
{
	if constexpr (std::same_as<typename _Data::value_type, wchar_t>)
		return std::vformat(format, std::make_wformat_args(values...));
	else
		return std::vformat(format, std::make_format_args(values...));
}

template <class _Data, class... _Args>
_Data describe_failure(const std::exception& failure)
{
	const std::vector<std::string> argument_types = { typeid(_Args).name()... };
	const auto serialized_types = utility::conversions::to_string<std::string>(argument_types);

	if constexpr (std::same_as<typename _Data::value_type, wchar_t>)
		return L"Unexpected exception: " + utility::conversions::to_wstring(failure.what()) + L"\nType arguments: " + utility::conversions::to_wstring(serialized_types);
	else
		return "Unexpected exception: " + std::string(failure.what()) + "\nType arguments: " + serialized_types;
}

template <class _Data, class... _Args>
_Data format_line(std::basic_string_view<typename _Data::value_type> format, _Args&... args)
{
	using char_type = typename _Data::value_type;

	try
	{
		std::tuple<decltype(resolve<char_type>(args))...> values{ resolve<char_type>(args)... };
		return std::apply([format](auto&... value)
			{
				return vformat_line<_Data>(format, value...);
			},
			values);
	}
	catch (const std::exception& failure)
	{
		return describe_failure<_Data, _Args...>(failure);
	}
}
} // namespace details

/// <summary>
/// A stretch of work traced at one level, returned by trace::scope; it converts to false when that level is off.
/// Each line it logs is an event of its own that carries the time since the scope was started.
/// </summary>
template <constraints::format_output _Data = std::wstring>
class trace_scope
{
public:
	using char_type = typename _Data::value_type;

	explicit operator bool() const noexcept
	{
		return _owner != nullptr;
	}

	[[nodiscard]] level line_level() const noexcept
	{
		return _level;
	}

	/// <summary>
	/// Writes one line like trace::log, under the same argument rules, with the time since the scope was started as its duration.
	/// A scope whose level is off formats nothing and calls no lazy argument.
	/// </summary>
	template <class... _Args>
		requires details::line_arguments<char_type, _Args...>
	void log(details::trace_format<char_type, details::argument_value_t<char_type, _Args>...> text, _Args&&... args) const
	{
		if (_owner == nullptr)
			return;

		const auto elapsed = std::chrono::steady_clock::now() - _started;
		_owner->_write(_level, text.location, elapsed, details::format_line<_Data>(text.format.get(), args...));
	}

private:
	friend class trace<_Data>;

	trace_scope() noexcept = default;

	trace_scope(trace<_Data>& owner, level scope_level, std::chrono::steady_clock::time_point started) noexcept
		: _owner(std::addressof(owner))
		, _level(scope_level)
		, _started(started)
	{
	}

	trace<_Data>* _owner = nullptr;
	level _level = level::debug;
	std::chrono::steady_clock::time_point _started{};
};

/// <summary>
/// Trace lines filtered by level: they wait in a thread-safe queue for consumers in the order they were written, or a sink gets each
/// as it is written. Format strings and text arguments have the character type of _Data, std::wstring unless given; other text does not compile.
/// </summary>
template <constraints::format_output _Data>
class trace
{
public:
	using char_type = typename _Data::value_type;

	/// <summary>
	/// Trace line given to the sink or returned by get_next_trace, get_next_trace_wait and get_next_trace_wait_for.
	/// </summary>
	class event
	{
	public:
		[[nodiscard]] level line_level() const noexcept
		{
			return _level;
		}

		/// <returns>The tag given to the constructor of the trace that wrote the line, 0 when it got none.</returns>
		[[nodiscard]] std::uint32_t tag() const noexcept
		{
			return _tag;
		}

		[[nodiscard]] std::thread::id thread_id() const noexcept
		{
			return _thread;
		}

		[[nodiscard]] std::source_location source_location() const noexcept
		{
			return _location;
		}

		[[nodiscard]] std::chrono::system_clock::time_point time() const noexcept
		{
			return _time;
		}

		/// <returns>The time since the scope of the line was started; empty for a line written outside a scope.</returns>
		[[nodiscard]] std::optional<std::chrono::steady_clock::duration> duration() const noexcept
		{
			return _duration;
		}

		[[nodiscard]] const _Data& data() const& noexcept
		{
			return _data;
		}

		[[nodiscard]] _Data data() && noexcept
		{
			return std::move(_data);
		}

	private:
		friend class trace;

		event(std::uint32_t trace_tag, level event_level, std::thread::id writer, std::source_location call_site, std::chrono::system_clock::time_point written_at, std::optional<std::chrono::steady_clock::duration> elapsed, _Data text)
			: _level(event_level)
			, _thread(writer)
			, _location(call_site)
			, _time(written_at)
			, _duration(elapsed)
			, _data(std::move(text))
			, _tag(trace_tag)
		{
		}

		level _level = level::debug;
		std::thread::id _thread{};
		std::source_location _location{};
		std::chrono::system_clock::time_point _time{};
		std::optional<std::chrono::steady_clock::duration> _duration{};
		_Data _data{};
		std::uint32_t _tag = 0;
	};

	using sink_type = std::function<void(event&&)>;
	using level_source_type = std::function<bool(level)>;

	trace() = default;

	explicit trace(std::uint32_t trace_tag)
		: _tag(trace_tag)
	{
	}

	explicit trace(sink_type sink, std::uint32_t trace_tag = 0)
		: _tag(trace_tag)
		, _sink(std::move(sink))
		, _has_sink(static_cast<bool>(_sink))
	{
	}

	virtual ~trace() = default;
	trace(const trace&) = delete;
	trace(trace&&) = delete;
	trace& operator=(const trace&) = delete;
	trace& operator=(trace&&) = delete;

	/// <summary>
	/// Writes the lines at least_important and at every more important level from now on; any thread may call it.
	/// </summary>
	void set_level(level least_important) noexcept
	{
		_threshold = static_cast<std::int16_t>(least_important);
	}

	/// <summary>
	/// Writes no line at any level until the next set_level.
	/// </summary>
	void disable() noexcept
	{
		_threshold = _disabled_threshold;
	}

	/// <summary>
	/// The level given to set_level, or std::nullopt after disable. A new trace writes debug and every more important level.
	/// </summary>
	[[nodiscard]] std::optional<level> current_level() const noexcept
	{
		const auto threshold = _threshold.load(std::memory_order_relaxed);
		if (threshold == _disabled_threshold)
			return std::nullopt;

		return static_cast<level>(threshold);
	}

	/// <summary>
	/// Gives every event from now on to the sink, on the writing thread and instead of the queue, so the get_next_trace functions get
	/// none; an empty sink returns the events to the queue. It waits for a running sink, which must not call it or log into this trace.
	/// </summary>
	void set_sink(sink_type sink)
	{
		const std::unique_lock lock(_callback_mutex);
		_sink.swap(sink);
		_has_sink = static_cast<bool>(_sink);
	}

	/// <summary>
	/// Asks the source about every level that passes set_level, on the writing thread and before a line is formatted; the line is
	/// written when it returns true. An empty source removes it. It waits for a running source, which must not call it.
	/// </summary>
	void set_level_source(level_source_type source)
	{
		const std::unique_lock lock(_callback_mutex);
		_level_source.swap(source);
		_has_level_source = static_cast<bool>(_level_source);
	}

	[[nodiscard]] bool enabled(level line_level) const
	{
		if (static_cast<std::int16_t>(line_level) > _threshold.load(std::memory_order_relaxed))
			return false;

		if (!_has_level_source)
			return true;

		const std::shared_lock lock(_callback_mutex);
		return !_level_source || _level_source(line_level);
	}

	/// <summary>
	/// Formats the arguments and writes one line when line_level is on. An argument callable without parameters and without a formatter
	/// is called only then, left to right. A temporary that is neither such a callable nor trivially copyable does not compile.
	/// </summary>
	template <class... _Args>
		requires details::line_arguments<char_type, _Args...>
	void log(level line_level, details::trace_format<char_type, details::argument_value_t<char_type, _Args>...> text, _Args&&... args)
	{
		if (!enabled(line_level))
			return;

		_write(line_level, text.location, std::nullopt, details::format_line<_Data>(text.format.get(), args...));
	}

	/// <summary>
	/// Starts a scope at line_level and its clock; the scope converts to false when that level is off. It must not outlive the trace.
	/// </summary>
	[[nodiscard]] trace_scope<_Data> scope(level line_level)
	{
		if (!enabled(line_level))
			return trace_scope<_Data>{};

		return trace_scope<_Data>(*this, line_level, std::chrono::steady_clock::now());
	}

	/// <summary>
	/// Keeps at most limit events in the queue from now on: a line written to a full queue drops the oldest event.
	/// </summary>
	void set_queue_limit(std::size_t limit) noexcept
	{
		_queue_limit = limit;
	}

	/// <returns>The number of events dropped so far because the queue was full.</returns>
	[[nodiscard]] std::uint64_t dropped_events() const noexcept
	{
		return _dropped_events;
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

#if defined(JANECEKVIT_HAS_JTHREAD)
	/// <returns>The next event, or std::nullopt when a stop is requested while the queue is empty.</returns>
	[[nodiscard]] std::optional<event> get_next_trace_wait(std::stop_token stop)
	{
		auto&& scope = _traceQueue.exclusive();
		if (!scope.wait(_event, std::move(stop), [&]
				{
					return !scope->empty();
				}))
			return std::nullopt;

		return _pop_front(scope);
	}
#endif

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
		if (_has_sink)
		{
			const std::shared_lock lock(_callback_mutex);
			if (_sink)
			{
				_sink(std::move(new_event));
				return;
			}
		}

		const std::size_t limit = _queue_limit;
		if (limit == 0)
		{
			_dropped_events++;
			return;
		}

		{
			auto&& scope = _traceQueue.exclusive();
			for (; scope->size() >= limit; _dropped_events++)
				scope->pop_front();

			scope->emplace_back(std::move(new_event));
		}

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
	mutable synchronization::concurrent::resource_owner_release<std::deque<event>> _traceQueue;

private:
	friend class trace_scope<_Data>;

	void _write(level line_level, const std::source_location& call_site, std::optional<std::chrono::steady_clock::duration> elapsed, _Data&& text)
	{
		_process(event(_tag, line_level, std::this_thread::get_id(), call_site, std::chrono::system_clock::now(), elapsed, std::move(text)));
	}

	static constexpr std::int16_t _disabled_threshold = -1;
	std::atomic<std::int16_t> _threshold{ static_cast<std::int16_t>(level::debug) };
	std::atomic<std::size_t> _queue_limit{ std::numeric_limits<std::size_t>::max() };
	std::atomic<std::uint64_t> _dropped_events{ 0 };
	const std::uint32_t _tag = 0;
	mutable std::shared_mutex _callback_mutex;
	sink_type _sink;
	level_source_type _level_source;
	std::atomic<bool> _has_sink{ false };
	std::atomic<bool> _has_level_source{ false };
};

/// <summary>
/// Writes one line like trace::log when target is not null; a null target formats nothing and calls no lazy argument.
/// </summary>
template <constraints::format_output _Data, class... _Args>
	requires details::line_arguments<typename _Data::value_type, _Args...>
void log(trace<_Data>* target, level line_level, details::trace_format<typename _Data::value_type, details::argument_value_t<typename _Data::value_type, _Args>...> text, _Args&&... args)
{
	if (target != nullptr)
		target->log(line_level, text, std::forward<_Args>(args)...);
}

} // namespace janecekvit::tracing

#else
#error "janecekvit/tracing/trace.h requires std::format (macOS 13.3+, GCC 13+, MSVC 2022+); check JANECEKVIT_HAS_STD_FORMAT before including it"
#endif
