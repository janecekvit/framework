#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/utility/conversions.h"

#include <algorithm>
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
#include <utility>

#if defined(JANECEKVIT_HAS_STD_FORMAT)
#include <format>
#endif

namespace janecekvit::exception
{
/// <summary>
/// Exception whose what() starts with the source location and the thread it was created on.
/// Its format and text are narrow; wide_exception takes wide ones.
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
		_inner_processing(std::forward<_Fmt>(format), std::move(arguments));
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
	friend class wide_exception;

#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_string_view _Fmt, class... _Args>
	void _inner_processing(_Fmt&& format, std::tuple<_Args...>&& arguments)
	{
		_error = _format_source_location();
		_error += _format_thread();
		try
		{
			_error += std::apply([&format](auto&&... format_arguments)
				{
					return std::vformat(format, std::make_format_args(format_arguments...));
				},
				std::move(arguments));
		}
		catch (const std::exception& format_error)
		{
			_error += "Unexpected exception: ";
			_error += format_error.what();
		}
	}
#else
	template <janecekvit::constraints::format_string_view _Fmt>
	void _inner_processing(_Fmt&& message)
	{
		_error = _format_source_location();
		_error += _format_thread();
		_error += message;
	}
#endif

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
/// Exception thrown with a wide format: wide_error() keeps the text exactly as given, what() holds it in the current C locale.
/// Where the locale cannot convert the text, what() keeps its ASCII characters and shows '?' for the others.
/// </summary>
class wide_exception : public exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
	explicit wide_exception(_Fmt&& format, std::tuple<_Args...> arguments = {}, std::source_location&& location = std::source_location::current(), std::thread::id&& thread = std::this_thread::get_id())
		: exception(std::move(location), std::move(thread))
	{
		_append(_format(std::forward<_Fmt>(format), std::move(arguments)));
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
		_append(std::wstring(std::wstring_view(message)));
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
	template <class _Fmt, class... _Args>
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
			return L"Unexpected exception: " + _widen(format_error.what());
		}
	}
#endif

	void _append(const std::wstring& message)
	{
		_wide_error = _widen(_error);
		_wide_error += message;
		_error += _narrow(message);
	}

	// All-ASCII text skips the locale conversion, which is slow; such text reads the same in every locale.
	static std::string _narrow(const std::wstring& text)
	{
		std::string narrowed;
		if (!std::ranges::all_of(text, _is_ascii<wchar_t>))
			narrowed = utility::conversions::to_string(text);

		if (narrowed.empty())
			narrowed = _ascii_or_question_mark<std::string>(text);

		return narrowed;
	}

	static std::wstring _widen(const std::string& text)
	{
		std::wstring widened;
		if (!std::ranges::all_of(text, _is_ascii<char>))
			widened = utility::conversions::to_wstring(text);

		if (widened.empty())
			widened = _ascii_or_question_mark<std::wstring>(text);

		return widened;
	}

	template <class _Target, class _Source>
	static _Target _ascii_or_question_mark(const _Source& text)
	{
		using target_char = typename _Target::value_type;

		_Target kept;
		kept.reserve(text.size());
		for (const auto character : text)
			kept += _is_ascii(character) ? static_cast<target_char>(character) : target_char{ '?' };

		return kept;
	}

	template <class _Char>
	static constexpr bool _is_ascii(_Char character) noexcept
	{
		return static_cast<std::make_unsigned_t<_Char>>(character) < 0x80;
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
