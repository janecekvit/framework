#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/conversions.h"

#include <concepts>
#include <cstddef>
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
/// A format text with the source location of the expression that wrote it. A text converts to it implicitly, so a constructor that
/// ends with the format arguments still learns where it was called. A string literal is checked against _Args while it converts.
/// </summary>
template <class _Char, class... _Args>
class located_format
{
public:
	template <std::size_t _Size>
		requires(sizeof...(_Args) > 0)
	consteval located_format(const _Char (&format)[_Size], std::source_location call_location = std::source_location::current())
		: text(format)
		, location(call_location)
	{
		static_cast<void>(std::basic_format_string<_Char, _Args...>(format));
	}

	template <class _Fmt>
		requires std::constructible_from<std::basic_string_view<_Char>, const _Fmt&> && (sizeof...(_Args) == 0 || !std::is_array_v<_Fmt>)
	located_format(const _Fmt& format, std::source_location call_location = std::source_location::current())
		: text(format)
		, location(std::move(call_location))
	{
	}

	template <class... _Unchecked>
		requires(sizeof...(_Unchecked) == 0 && sizeof...(_Args) > 0)
	located_format(const located_format<_Char, _Unchecked...>& unchecked) noexcept
		: text(unchecked.text)
		, location(unchecked.location)
	{
	}

	std::basic_string_view<_Char> text;
	std::source_location location;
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
	explicit exception(located_format<char, std::type_identity_t<_Args>...> format, _Args&&... arguments)
		: std::exception()
		, _location(std::move(format.location))
		, _thread(std::this_thread::get_id())
	{
		_inner_processing(_format(format.text, arguments...));
	}

	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(_format(std::string_view(format), arguments...));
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
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing({});
	}

	exception(const exception&) = default;

	exception(exception&& other) noexcept
		: exception(std::as_const(other))
	{
	}

	exception& operator=(const exception&) = default;

	exception& operator=(exception&& other) noexcept
	{
		return *this = std::as_const(other);
	}

	virtual ~exception() = default;

	[[nodiscard]] const char* what() const noexcept override
	{
		return _error->c_str();
	}

	[[nodiscard]] const std::string& error() const noexcept
	{
		return *_error;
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
		auto text = _format_source_location();
		text += _format_thread();
		text += message;
		_error = std::make_shared<const std::string>(std::move(text));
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
	std::shared_ptr<const std::string> _error;
	std::source_location _location;
	std::thread::id _thread;
};

} // namespace janecekvit::exception

#include "janecekvit/exception/wide_exception.h"
