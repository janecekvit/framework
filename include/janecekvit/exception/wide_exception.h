#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/exception.h"
#include "janecekvit/utility/conversions.h"

#include <exception>
#include <source_location>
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
/// Exception thrown with a wide format: wide_error() keeps the text exactly as given, what() holds it encoded as UTF-8.
/// </summary>
class wide_exception : public exception
{
public:
#if defined(JANECEKVIT_HAS_STD_FORMAT)
	template <class... _Args>
		requires(janecekvit::constraints::has_formatter<_Args, wchar_t> && ...)
	explicit wide_exception(located_format<wchar_t> format, _Args&&... arguments)
		: exception(std::move(format.location), std::move(format.thread_id))
	{
		_inner_processing(_format(format.text, arguments...));
	}

	/// <summary>
	/// A tuple is not unpacked into the format: pass its elements as the arguments.
	/// </summary>
	template <class... _Args>
	wide_exception(located_format<wchar_t>, std::tuple<_Args...>) = delete;

	template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
	wide_exception(std::source_location&& location, std::thread::id&& thread, _Fmt&& format, _Args&&... arguments)
		: wide_exception(located_format<wchar_t>(format, std::move(location), std::move(thread)), std::forward<_Args>(arguments)...)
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
	template <class... _Args>
	static std::wstring _format(std::wstring_view format, _Args&... arguments)
	{
		if constexpr (sizeof...(_Args) == 0)
		{
			return std::wstring(format);
		}
		else
		{
			try
			{
				return std::vformat(format, std::make_wformat_args(arguments...));
			}
			catch (const std::exception& format_error)
			{
				return L"Unexpected exception: " + utility::conversions::to_wstring(format_error.what()) + L" Format: " + std::wstring(format);
			}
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

template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<wide_exception, _Fmt, _Args...>;

} // namespace janecekvit::exception
