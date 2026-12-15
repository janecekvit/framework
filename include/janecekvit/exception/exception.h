#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/conversions.h"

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
/// <summary>
/// Exception whose what() starts with the source location, its file named without the directory, and the thread it was created on.
/// Its format and text are narrow, wide_exception takes wide ones; the text is a std::format string only when arguments follow it.
/// </summary>
class exception : public std::exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	exception(_Fmt&& format, std::tuple<_Args...> arguments = {}, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: std::exception()
		, _location(std::move(location))
		, _thread(std::move(thread))
	{
		_inner_processing(_format(std::forward<_Fmt>(format), std::move(arguments)));
	}

	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: exception(std::forward<_Fmt>(format), std::forward_as_tuple(std::forward<_Args>(arguments)...), std::move(location), std::move(thread))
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
		return std::format("File: {}({}:{}) '{}'. ", _file_name(), _location.line(), _location.column(), _location.function_name());
#else
		std::ostringstream stream;
		stream << "File: " << _file_name() << "(" << _location.line() << ":" << _location.column() << ") '" << _location.function_name() << "'. ";
		return stream.str();
#endif
	}

	std::string_view _file_name() const noexcept
	{
		const std::string_view path = _location.file_name();
		const auto separator = path.find_last_of("/\\");
		return separator == std::string_view::npos ? path : path.substr(separator + 1);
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
/// Exception thrown with a wide format: wide_error() keeps the text exactly as given, what() holds it encoded as UTF-8.
/// </summary>
class wide_exception : public exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
	explicit wide_exception(_Fmt&& format, std::tuple<_Args...> arguments = {}, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: exception(std::move(location), std::move(thread))
	{
		_inner_processing(_format(std::forward<_Fmt>(format), std::move(arguments)));
	}

	template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
	wide_exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: wide_exception(std::forward<_Fmt>(format), std::forward_as_tuple(std::forward<_Args>(arguments)...), std::move(location), std::move(thread))
	{
	}

#else
	template <janecekvit::constraints::format_wstring_view _Fmt>
	explicit wide_exception(_Fmt&& message, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: exception(std::move(location), std::move(thread))
	{
		_inner_processing(std::wstring(std::wstring_view(message)));
	}
#endif

	/// <summary>
	/// The text of what() in wide characters: the same location and thread, then the text as it was thrown.
	/// </summary>
	[[nodiscard]] const std::wstring& wide_error() const noexcept
	{
		return _wide_error;
	}

private:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_wstring_view _Fmt>
	static std::wstring _format(_Fmt&& text, std::tuple<>&&)
	{
		return std::wstring(std::wstring_view(text));
	}

	template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
		requires(sizeof...(_Args) > 0)
	static std::wstring _format(_Fmt&& format, std::tuple<_Args...>&& arguments)
	{
		try
		{
			return std::apply([&format](auto&&... format_arguments)
				{
					return std::vformat(format, std::make_wformat_args(format_arguments...));
				},
				std::move(arguments));
		}
		catch (const std::exception& format_error)
		{
			return L"Unexpected exception: " + utility::conversions::to_wstring(format_error.what()) + L" Format: " + std::wstring(std::wstring_view(format));
		}
	}
#endif

	void _inner_processing(const std::wstring& message)
	{
		_wide_error = utility::conversions::to_wstring(_error);
		_wide_error += message;
		_error += utility::conversions::to_string(message);
	}

	std::wstring _wide_error;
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
		throw _Exception(std::move(format), std::forward_as_tuple(arguments...), std::move(location), std::move(thread));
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

template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<wide_exception, _Fmt, _Args...>;

} // namespace janecekvit::exception
