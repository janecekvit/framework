#pragma once
#include "janecekvit/compatibility/compiler_support.h"
#include "janecekvit/constraints/constraints.h"
#include "janecekvit/exception/narrow_exception.h"
#include "janecekvit/exception/wide_exception.h"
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
using exception [[deprecated("use narrow_exception")]] = narrow_exception;

/// <summary>
/// Throws _Exception from its constructor, built from the format, the arguments and the call site.
/// Without _Exception given, a narrow format throws narrow_exception and a wide format wide_exception.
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
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<narrow_exception, _Fmt, _Args...>;

template <janecekvit::constraints::format_wstring_view _Fmt, class... _Args>
throw_exception(_Fmt&&, _Args&&...) -> throw_exception<wide_exception, _Fmt, _Args...>;

} // namespace janecekvit::exception
