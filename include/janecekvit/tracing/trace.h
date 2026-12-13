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
#include <cstdint>
#include <exception>
#include <format>
#include <functional>
#include <memory>
#include <optional>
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
/// Severity of a trace line, from the least to the most important. The gaps between the values take custom levels,
/// for example static_cast<level>(60) between info and notice.
/// </summary>
enum class level : std::uint8_t
{
	verbose = 0,
	debug = 25,
	info = 50,
	notice = 75,
	warning = 100,
	error = 125,
	critical = 150,
	alert = 175,
	emergency = 200
};

/// <summary>
/// Maps a level to a syslog severity, 0 for emergency to 7 for debug; verbose maps to 7 and a custom level like the named level below it.
/// </summary>
[[nodiscard]] constexpr int to_syslog_severity(level line_level) noexcept
{
	if (line_level >= level::emergency)
		return 0;
	if (line_level >= level::alert)
		return 1;
	if (line_level >= level::critical)
		return 2;
	if (line_level >= level::error)
		return 3;
	if (line_level >= level::warning)
		return 4;
	if (line_level >= level::notice)
		return 5;
	if (line_level >= level::info)
		return 6;
	return 7;
}

template <constraints::format_outout _Data>
class trace;

namespace details
{
template <class _T, class _Char>
concept has_formatter = std::default_initializable<std::formatter<std::remove_cvref_t<_T>, _Char>>;

template <class _T, class _Char>
concept lazy_argument = !has_formatter<_T, _Char> && std::invocable<_T&>;

template <class _T>
concept narrow_string = std::same_as<_T, std::string> || std::same_as<_T, std::string_view> || std::same_as<_T, const char*> || std::same_as<_T, char*> || (std::is_array_v<_T> && std::same_as<std::remove_cv_t<std::remove_extent_t<_T>>, char>);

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
using argument_value_t = std::conditional_t<std::same_as<_Char, wchar_t> && narrow_string<typename produced_value<std::remove_reference_t<_Arg>, _Char>::type>, std::wstring, typename produced_value<std::remove_reference_t<_Arg>, _Char>::type>;

// to_wstring returns an empty string for text the C locale cannot convert; a line must not lose such an argument.
inline std::wstring widen_text(std::string_view text)
{
	auto converted = utility::conversions::to_wstring(std::string(text));
	if (!converted.empty() || text.empty())
		return converted;

	std::wstring replaced;
	replaced.reserve(text.size());
	for (const char unit : text)
		replaced += static_cast<unsigned char>(unit) < 0x80 ? static_cast<wchar_t>(unit) : L'?';

	return replaced;
}

template <class _Char, class _Value>
decltype(auto) widen(_Value&& value)
{
	if constexpr (std::same_as<_Char, wchar_t> && narrow_string<std::remove_cvref_t<_Value>>)
		return widen_text(std::string_view(value));
	else if constexpr (std::is_lvalue_reference_v<_Value>)
		return (value);
	else
		return std::remove_cvref_t<_Value>(std::move(value));
}

template <class _Char, class _T>
decltype(auto) resolve(_T& argument)
{
	if constexpr (lazy_argument<_T, _Char>)
		return widen<_Char>(std::invoke(argument));
	else
		return widen<_Char>(argument);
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
} // namespace details

/// <summary>
/// One line of a trace at one level, returned by trace::at and the level-named members of trace.
/// It is empty, and converts to false, when its level is off; log then does nothing.
/// </summary>
template <constraints::format_outout _Data>
class trace_line
{
public:
	using char_type = typename _Data::value_type;

	trace_line() noexcept = default;
	trace_line(const trace_line&) = delete;
	trace_line(trace_line&&) = delete;
	trace_line& operator=(const trace_line&) = delete;
	trace_line& operator=(trace_line&&) = delete;
	~trace_line() = default;

	explicit operator bool() const noexcept
	{
		return _owner != nullptr;
	}

	[[nodiscard]] level line_level() const noexcept
	{
		return _level;
	}

	/// <summary>
	/// Formats the arguments and queues the line; an empty line evaluates nothing. An argument callable without parameters and without a formatter
	/// is called here, left to right, only for a written line. A temporary that is neither such a callable nor trivially copyable does not compile.
	/// </summary>
	template <class... _Args>
		requires(details::has_formatter<details::argument_value_t<char_type, _Args>, char_type> && ...) && (details::passed_without_cost<_Args, char_type> && ...)
	void log(details::trace_format<char_type, details::argument_value_t<char_type, _Args>...> text, _Args&&... args) const
	{
		if (_owner == nullptr)
			return;

		_owner->_write(_level, text.location, _format(text.format.get(), args...));
	}

private:
	friend class trace<_Data>;

	trace_line(trace<_Data>& owner, level logged_level) noexcept
		: _owner(std::addressof(owner))
		, _level(logged_level)
	{
	}

	template <class... _Args>
	static _Data _format(std::basic_string_view<char_type> format, _Args&... args)
	{
		try
		{
			std::tuple<decltype(details::resolve<char_type>(args))...> values{ details::resolve<char_type>(args)... };
			return std::apply([format](auto&... value)
				{
					return _vformat(format, value...);
				},
				values);
		}
		catch (const std::exception& failure)
		{
			return _describe_failure<_Args...>(failure);
		}
	}

	template <class... _Values>
	static _Data _vformat(std::basic_string_view<char_type> format, _Values&... values)
	{
		if constexpr (std::same_as<char_type, wchar_t>)
			return std::vformat(format, std::make_wformat_args(values...));
		else
			return std::vformat(format, std::make_format_args(values...));
	}

	template <class... _Args>
	static _Data _describe_failure(const std::exception& failure)
	{
		const std::vector<std::string> argument_types = { typeid(_Args).name()... };
		const auto serialized_types = utility::conversions::to_string<std::string>(argument_types);

		if constexpr (std::same_as<char_type, wchar_t>)
			return L"Unexpected exception: " + utility::conversions::to_wstring(failure.what()) + L"\nType arguments: " + utility::conversions::to_wstring(serialized_types);
		else
			return "Unexpected exception: " + std::string(failure.what()) + "\nType arguments: " + serialized_types;
	}

	trace<_Data>* _owner = nullptr;
	level _level = level::verbose;
};

/// <summary>
/// Thread-safe queue of trace lines filtered by level; consumers take them in the order they were written.
/// </summary>
template <constraints::format_outout _Data>
class trace
{
public:
	using char_type = typename _Data::value_type;

	/// <summary>
	/// Trace line returned by get_next_trace, get_next_trace_wait and get_next_trace_wait_for.
	/// </summary>
	class event
	{
	public:
		[[nodiscard]] level line_level() const noexcept
		{
			return _level;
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

		event(level event_level, std::thread::id writer, std::source_location call_site, std::chrono::system_clock::time_point written_at, _Data text)
			: _level(event_level)
			, _thread(writer)
			, _location(call_site)
			, _time(written_at)
			, _data(std::move(text))
		{
		}

		level _level = level::verbose;
		std::thread::id _thread{};
		std::source_location _location{};
		std::chrono::system_clock::time_point _time{};
		_Data _data{};
	};

	trace() = default;
	virtual ~trace() = default;
	trace(const trace&) = delete;
	trace(trace&&) = delete;
	trace& operator=(const trace&) = delete;
	trace& operator=(trace&&) = delete;

	/// <summary>
	/// Writes the lines at minimum and above from now on; any thread may call it.
	/// </summary>
	void set_level(level minimum) noexcept
	{
		_minimum_level = static_cast<std::uint16_t>(minimum);
	}

	/// <summary>
	/// Writes no line at any level until the next set_level.
	/// </summary>
	void disable() noexcept
	{
		_minimum_level = _disabled_level;
	}

	/// <summary>
	/// The level given to set_level, or std::nullopt after disable. A new trace writes every level.
	/// </summary>
	[[nodiscard]] std::optional<level> current_level() const noexcept
	{
		const auto minimum = _minimum_level.load(std::memory_order_relaxed);
		if (minimum == _disabled_level)
			return std::nullopt;

		return static_cast<level>(minimum);
	}

	[[nodiscard]] bool enabled(level line_level) const noexcept
	{
		return static_cast<std::uint16_t>(line_level) >= _minimum_level.load(std::memory_order_relaxed);
	}

	/// <summary>
	/// A line at line_level, empty when that level is off.
	/// </summary>
	[[nodiscard]] trace_line<_Data> at(level line_level) noexcept
	{
		if (!enabled(line_level))
			return trace_line<_Data>{};

		return trace_line<_Data>(*this, line_level);
	}

	[[nodiscard]] trace_line<_Data> verbose() noexcept
	{
		return at(level::verbose);
	}

	[[nodiscard]] trace_line<_Data> debug() noexcept
	{
		return at(level::debug);
	}

	[[nodiscard]] trace_line<_Data> info() noexcept
	{
		return at(level::info);
	}

	[[nodiscard]] trace_line<_Data> notice() noexcept
	{
		return at(level::notice);
	}

	[[nodiscard]] trace_line<_Data> warning() noexcept
	{
		return at(level::warning);
	}

	[[nodiscard]] trace_line<_Data> error() noexcept
	{
		return at(level::error);
	}

	[[nodiscard]] trace_line<_Data> critical() noexcept
	{
		return at(level::critical);
	}

	[[nodiscard]] trace_line<_Data> alert() noexcept
	{
		return at(level::alert);
	}

	[[nodiscard]] trace_line<_Data> emergency() noexcept
	{
		return at(level::emergency);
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

private:
	friend class trace_line<_Data>;

	void _write(level line_level, const std::source_location& call_site, _Data&& text)
	{
		_process(event(line_level, std::this_thread::get_id(), call_site, std::chrono::system_clock::now(), std::move(text)));
	}

	static constexpr std::uint16_t _disabled_level = 256;
	std::atomic<std::uint16_t> _minimum_level{ 0 };
};

} // namespace janecekvit::tracing

#else
#warning "Tracing module requires std::format support (macOS 13.3+, GCC 14+, MSVC 2022+)"
#endif
