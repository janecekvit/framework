#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/conversions.h"

#include <exception>
#include <iostream>
#include <memory>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

namespace janecekvit::exception
{
/// <summary>
/// Exception whose what() starts with the source location and the thread it was created on.
/// The text is a std::format string only when arguments follow it; a wide text is stored as UTF-8.
/// </summary>
class exception : public std::exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_view _Fmt, class... _Args>
	exception(_Fmt&& format, std::tuple<_Args...> arguments = {}, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(std::forward<_Fmt>(format), std::move(arguments));
	}

	template <janecekvit::constraints::format_view _Fmt, class... _Args>
	exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: exception(std::forward<_Fmt>(format), std::forward_as_tuple(std::forward<_Args>(arguments)...), std::move(location), std::move(thread))
	{
	}

#else
	template <janecekvit::constraints::format_view _Fmt, class... _Args>
	exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(std::forward<_Fmt>(message));
	}
#endif

	exception(std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		: exception("", std::tuple<>{}, std::move(location), std::move(thread))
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
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_view _Fmt>
	void _inner_processing(_Fmt&& text, std::tuple<>&&)
	{
		_error = _format_source_location();
		_error += _format_thread();
		_append_text(text);
	}

	template <janecekvit::constraints::format_view _Fmt, class... _Args>
		requires(sizeof...(_Args) > 0)
	void _inner_processing(_Fmt&& format, std::tuple<_Args...>&& arguments)
	{
		_error = _format_source_location();
		_error += _format_thread();
		try
		{
			if constexpr (std::is_constructible_v<std::wstring_view, _Fmt>)
			{
				const std::wstring wide_error = std::apply([&format](auto&&... format_arguments)
					{
						return std::vformat(format, std::make_wformat_args(format_arguments...));
					},
					std::move(arguments));
				_error += utility::conversions::to_utf8(wide_error);
			}
			else
			{
				_error += std::apply([&format](auto&&... format_arguments)
					{
						return std::vformat(format, std::make_format_args(format_arguments...));
					},
					std::move(arguments));
			}
		}
		catch (const std::exception& format_error)
		{
			_error += "Unexpected exception: ";
			_error += format_error.what();
			_error += " Format: ";
			_append_text(format);
		}
	}
#else
	template <janecekvit::constraints::format_view _Fmt>
	void _inner_processing(_Fmt&& message)
	{
		_error = _format_source_location();
		_error += _format_thread();
		_append_text(message);
	}
#endif

	template <class _Text>
	void _append_text(const _Text& text)
	{
		if constexpr (std::is_constructible_v<std::wstring_view, const _Text&>)
			_error += utility::conversions::to_utf8(std::wstring_view(text));
		else
			_error += std::string_view(text);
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
/// </summary>
template <class _Exception, janecekvit::constraints::format_view _Fmt, class... _Args>
class throw_exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	constexpr throw_exception(_Fmt&& format = {}, _Args&&... arguments, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
	{
		throw _Exception(std::move(format), std::forward_as_tuple(arguments...), std::move(location), std::move(thread));
	}
#else
	constexpr throw_exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
	{
		throw _Exception(std::move(message), std::move(location), std::move(thread));
	}
#endif
};

template <janecekvit::constraints::format_view _Fmt, class... _Args>
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<exception, _Fmt, _Args...>;

} // namespace janecekvit::exception
