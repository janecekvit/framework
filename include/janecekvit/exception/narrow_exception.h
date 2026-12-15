#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"

#include <exception>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

namespace janecekvit::exception
{
/// <summary>
/// Exception whose what() starts with the source location and the thread it was created on.
/// Its format and text are narrow, wide_exception takes wide ones; the text is a std::format string only when arguments follow it.
/// </summary>
class narrow_exception : public std::exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	narrow_exception(_Fmt&& format, std::tuple<_Args...> arguments = {}, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(_format(std::forward<_Fmt>(format), std::move(arguments)));
	}

	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	narrow_exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: narrow_exception(std::forward<_Fmt>(format), std::forward_as_tuple(std::forward<_Args>(arguments)...), std::move(location), std::move(thread))
	{
	}

#else
	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	narrow_exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(std::string(std::string_view(message)));
	}
#endif

	narrow_exception(std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
#if defined(JANECEKVIT_HAS_STD_FORMAT)
		: narrow_exception("", std::tuple<>{}, std::move(location), std::move(thread))
#else
		: narrow_exception("", std::move(location), std::move(thread))
#endif
	{
	}

	virtual ~narrow_exception() = default;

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
	template <janecekvit::constraints::format_string_view _Fmt>
	static std::string _format(_Fmt&& text, std::tuple<>&&)
	{
		return std::string(std::string_view(text));
	}

	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
		requires(sizeof...(_Args) > 0)
	static std::string _format(_Fmt&& format, std::tuple<_Args...>&& arguments)
	{
		try
		{
			return std::apply([&format](auto&&... format_arguments)
				{
					return std::vformat(format, std::make_format_args(format_arguments...));
				},
				std::move(arguments));
		}
		catch (const std::exception& format_error)
		{
			return "Unexpected exception: " + std::string(format_error.what()) + " Format: " + std::string(std::string_view(format));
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

} // namespace janecekvit::exception
