#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/conversions.h"

#include <concepts>
#include <exception>
#include <memory>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

namespace janecekvit::exception
{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
/// <summary>
/// A format text with the source location and the thread of the expression that wrote it.
/// A text converts to it implicitly, so a constructor that ends with the format arguments still learns where it was called.
/// </summary>
template <class _Char>
class located_format
{
public:
	template <class _Fmt>
		requires std::constructible_from<std::basic_string_view<_Char>, const _Fmt&>
	located_format(const _Fmt& format, std::source_location call_location = std::source_location::current(), std::thread::id call_thread = std::this_thread::get_id())
		: text(format)
		, location(std::move(call_location))
		, thread_id(std::move(call_thread))
	{
	}

	std::basic_string_view<_Char> text;
	std::source_location location;
	std::thread::id thread_id;
};
#endif

/// <summary>
/// Exception whose what() starts with the source location and the thread it was created on.
/// Its format and text are narrow, wide_exception takes wide ones; the text is a std::format string only when arguments follow it.
/// </summary>
class exception : public std::exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <class... _Args>
		requires(janecekvit::constraints::has_formatter<_Args, char> && ...)
	explicit exception(located_format<char> format, _Args&&... arguments)
		: std::exception()
		, _location(std::move(format.location))
		, _thread(std::move(format.thread_id))
	{
		_inner_processing(_format(format.text, arguments...));
	}

	/// <summary>
	/// A tuple is not unpacked into the format: pass its elements as the arguments.
	/// </summary>
	template <class... _Args>
	exception(located_format<char>, std::tuple<_Args...>) = delete;

	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: exception(located_format<char>(format, std::move(location), std::move(thread)), std::forward<_Args>(arguments)...)
	{
	}

#else
	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(std::string(std::string_view(message)));
	}
#endif

	exception(std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		: exception(located_format<char>("", std::move(location), std::move(thread)))
#else
		: exception("", std::move(location), std::move(thread))
#endif
	{
	}

	virtual ~exception() = default;

	[[nodiscard]] const char* what() const noexcept override
	{
		return _error.c_str();
	}

	[[nodiscard]] const std::string& error() const noexcept
	{
		return _error;
	}

	[[nodiscard]] const std::source_location& source_location() const noexcept
	{
		return _location;
	}

	[[nodiscard]] const std::thread::id& thread_id() const noexcept
	{
		return _thread;
	}

private:
	friend class wide_exception;

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <class... _Args>
	static std::string _format(std::string_view format, _Args&... arguments)
	{
		if constexpr (sizeof...(_Args) == 0)
		{
			return std::string(format);
		}
		else
		{
			try
			{
				return std::vformat(format, std::make_format_args(arguments...));
			}
			catch (const std::exception& format_error)
			{
				return "Unexpected exception: " + std::string(format_error.what()) + " Format: " + std::string(format);
			}
		}
	}
#endif

	void _inner_processing(const std::string& message)
	{
		_error = _format_source_location();
		_error += _format_thread();
		_error += message;
	}

private:
	std::string _format_source_location() const
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		return std::format("File: {}({}:{}) '{}'. ", _location.file_name(), _location.line(), _location.column(), _location.function_name());
#else
		std::ostringstream stream;
		stream << "File: " << _location.file_name() << "(" << _location.line() << ":" << _location.column() << ") '" << _location.function_name() << "'. ";
		return stream.str();
#endif
	}

	std::string _format_thread() const
	{
#if defined(JANECEKVIT_HAS_STD_FORMAT) && defined(__cpp_lib_formatters)
		return std::format("Thread: {}. ", _thread);
#else
		std::ostringstream stream;
		stream << "Thread: " << _thread << ". ";
		return stream.str();
#endif
	}

private:
	std::string _error;
	std::source_location _location;
	std::thread::id _thread;
};

/// <summary>
/// Throws _Exception from its constructor, built from the format, the arguments and the call site.
/// Without _Exception given, a narrow format throws exception and a wide format wide_exception.
/// </summary>
template <class _Exception, janecekvit::constraints::format_view _Fmt, class... _Args>
class throw_exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	constexpr throw_exception(_Fmt&& format = {}, _Args&&... arguments, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
	{
		throw _Exception(std::move(location), std::move(thread), std::move(format), std::forward<_Args>(arguments)...);
	}
#else
	constexpr throw_exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
	{
		throw _Exception(std::move(message), std::move(location), std::move(thread));
	}
#endif
};

template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<exception, _Fmt, _Args...>;

} // namespace janecekvit::exception

#include "janecekvit/exception/wide_exception.h"
