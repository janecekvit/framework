#pragma once
/*
Licensed under the MIT License <http://opensource.org/licenses/MIT>.
Copyright (c) 2026 Vit Janecek. All rights reserved.

extension_method.h
Purpose:	header file contains extension methods applied through operator |

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
*/

#include "janecekvit/compatibility/compiler_support.h"

#include <concepts>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace janecekvit::extensions
{

template <class _Callable>
class extension_method;

template <class _Callable>
class extension_method_with_arguments;

/// <summary>
/// is_extension_method_v is true for extension_method and extension_method_with_arguments specializations.
/// Such types are never treated as a subject of operator |, so ext1 | ext2 always composes.
/// </summary>
template <class _Type>
inline constexpr bool is_extension_method_v = false;

template <class _Callable>
inline constexpr bool is_extension_method_v<extension_method<_Callable>> = true;

template <class _Callable>
inline constexpr bool is_extension_method_v<extension_method_with_arguments<_Callable>> = true;

namespace details
{
template <class _First, class _Second>
class composed_extension
{
public:
	constexpr composed_extension(_First first, _Second second) noexcept(std::is_nothrow_move_constructible_v<_First> && std::is_nothrow_move_constructible_v<_Second>)
		: _first(std::move(first))
		, _second(std::move(second))
	{
	}

	template <class _Subject>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _First&, _Subject> && std::is_nothrow_invocable_v<const _Second&, std::invoke_result_t<const _First&, _Subject>>)
		-> std::invoke_result_t<const _Second&, std::invoke_result_t<const _First&, _Subject>>
	{
		return std::invoke(_second, std::invoke(_first, std::forward<_Subject>(subject)));
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _First _first;
	JANECEKVIT_NO_UNIQUE_ADDRESS _Second _second;
};

template <class _Predicate>
class negated_predicate
{
public:
	constexpr explicit negated_predicate(_Predicate predicate) noexcept(std::is_nothrow_move_constructible_v<_Predicate>)
		: _predicate(std::move(predicate))
	{
	}

	template <class _Subject>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _Predicate&, _Subject> && noexcept(!std::declval<std::invoke_result_t<const _Predicate&, _Subject>>()))
		-> decltype(!std::declval<std::invoke_result_t<const _Predicate&, _Subject>>())
	{
		return !std::invoke(_predicate, std::forward<_Subject>(subject));
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _Predicate _predicate;
};

template <class _First, class _Second>
class predicate_conjunction
{
public:
	constexpr predicate_conjunction(_First first, _Second second) noexcept(std::is_nothrow_move_constructible_v<_First> && std::is_nothrow_move_constructible_v<_Second>)
		: _first(std::move(first))
		, _second(std::move(second))
	{
	}

	template <class _Subject>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _First&, _Subject&> && std::is_nothrow_invocable_v<const _Second&, _Subject&> && noexcept(std::declval<std::invoke_result_t<const _First&, _Subject&>>() && std::declval<std::invoke_result_t<const _Second&, _Subject&>>()))
		-> decltype(std::declval<std::invoke_result_t<const _First&, _Subject&>>() && std::declval<std::invoke_result_t<const _Second&, _Subject&>>())
	{
		return std::invoke(_first, subject) && std::invoke(_second, subject);
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _First _first;
	JANECEKVIT_NO_UNIQUE_ADDRESS _Second _second;
};

template <class _First, class _Second>
class predicate_disjunction
{
public:
	constexpr predicate_disjunction(_First first, _Second second) noexcept(std::is_nothrow_move_constructible_v<_First> && std::is_nothrow_move_constructible_v<_Second>)
		: _first(std::move(first))
		, _second(std::move(second))
	{
	}

	template <class _Subject>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _First&, _Subject&> && std::is_nothrow_invocable_v<const _Second&, _Subject&> && noexcept(std::declval<std::invoke_result_t<const _First&, _Subject&>>() || std::declval<std::invoke_result_t<const _Second&, _Subject&>>()))
		-> decltype(std::declval<std::invoke_result_t<const _First&, _Subject&>>() || std::declval<std::invoke_result_t<const _Second&, _Subject&>>())
	{
		return std::invoke(_first, subject) || std::invoke(_second, subject);
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _First _first;
	JANECEKVIT_NO_UNIQUE_ADDRESS _Second _second;
};

template <class _Callable, class... _Arguments>
class bound_extension
{
public:
	constexpr bound_extension(_Callable callable, std::tuple<_Arguments...> arguments) noexcept(std::is_nothrow_move_constructible_v<_Callable> && std::is_nothrow_move_constructible_v<std::tuple<_Arguments...>>)
		: _callable(std::move(callable))
		, _arguments(std::move(arguments))
	{
	}

	template <class _Subject>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject, const _Arguments&...>)
		-> std::invoke_result_t<const _Callable&, _Subject, const _Arguments&...>
	{
		return _invoke(std::forward<_Subject>(subject), std::index_sequence_for<_Arguments...>{});
	}

private:
	template <class _Subject, std::size_t... _Indexes>
	constexpr decltype(auto) _invoke(_Subject&& subject, std::index_sequence<_Indexes...>) const noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject, const _Arguments&...>)
	{
		return std::invoke(_callable, std::forward<_Subject>(subject), std::get<_Indexes>(_arguments)...);
	}

	JANECEKVIT_NO_UNIQUE_ADDRESS _Callable _callable;
	JANECEKVIT_NO_UNIQUE_ADDRESS std::tuple<_Arguments...> _arguments;
};
} // namespace details

/// <summary>
/// extension_method wraps a callable that takes the subject as its only argument and makes it usable
/// as an extension method: subject | extension calls extension(subject).
/// The operators are hidden friends, found only by argument-dependent lookup on the extension,
/// so they work on any type, including std and third-party types, without a using directive.
/// A subject the callable does not accept removes operator | from overload resolution
/// instead of failing inside the callable.
///	- subject | extension applies the extension.
///	- extension1 | extension2 composes them: subject | (extension1 | extension2) == (subject | extension1) | extension2.
///	- !extension, extension1 && extension2, extension1 || extension2 build predicates; they combine extensions only,
///	  the built-in operators over bool stay untouched, and short-circuit happens when the predicate is applied.
/// The extension is also a function object, so it can be passed to std::ranges algorithms as a predicate or projection.
/// Operator | binds tighter than && and ||: write subject | (extension1 && extension2).
/// </summary>
/// <example>
/// <code>
/// inline constexpr extensions::extension_method is_even{ [](int value) noexcept
///	{
///		return value % 2 == 0;
///	} };
///
/// bool result = 4 | is_even;
/// auto count = std::ranges::count_if(values, is_even && !is_negative);
/// </code>
/// </example>
template <class _Callable>
class [[nodiscard]] extension_method
{
public:
	constexpr explicit extension_method(_Callable callable) noexcept(std::is_nothrow_move_constructible_v<_Callable>)
		: _callable(std::move(callable))
	{
	}

	/// <summary>
	/// Applies the extension to the subject.
	/// </summary>
	template <class _Subject>
		requires std::invocable<const _Callable&, _Subject>
	constexpr decltype(auto) operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject>)
	{
		return std::invoke(_callable, std::forward<_Subject>(subject));
	}

	/// <summary>
	/// Applies the extension to the subject: subject | extension.
	/// </summary>
	template <class _Subject>
		requires(!is_extension_method_v<std::remove_cvref_t<_Subject>>) && std::invocable<const _Callable&, _Subject>
	friend constexpr decltype(auto) operator|(_Subject&& subject, const extension_method& extension) noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject>)
	{
		return std::invoke(extension._callable, std::forward<_Subject>(subject));
	}

	/// <summary>
	/// Composes two extensions: the result applies first, then second to its result.
	/// </summary>
	template <class _Other>
	[[nodiscard]] friend constexpr auto operator|(extension_method first, extension_method<_Other> second)
	{
		return extension_method<details::composed_extension<extension_method, extension_method<_Other>>>{
			{ std::move(first), std::move(second) }
		};
	}

	/// <summary>
	/// Negates a predicate extension.
	/// </summary>
	[[nodiscard]] friend constexpr auto operator!(extension_method predicate)
	{
		return extension_method<details::negated_predicate<extension_method>>{ details::negated_predicate<extension_method>{ std::move(predicate) } };
	}

	/// <summary>
	/// Builds a predicate that holds when both predicates hold; the second one is applied only when the first one holds.
	/// </summary>
	template <class _Other>
	[[nodiscard]] friend constexpr auto operator&&(extension_method first, extension_method<_Other> second)
	{
		return extension_method<details::predicate_conjunction<extension_method, extension_method<_Other>>>{
			{ std::move(first), std::move(second) }
		};
	}

	/// <summary>
	/// Builds a predicate that holds when either predicate holds; the second one is applied only when the first one does not hold.
	/// </summary>
	template <class _Other>
	[[nodiscard]] friend constexpr auto operator||(extension_method first, extension_method<_Other> second)
	{
		return extension_method<details::predicate_disjunction<extension_method, extension_method<_Other>>>{
			{ std::move(first), std::move(second) }
		};
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _Callable _callable;
};

/// <summary>
/// User-defined deduction guide CTAD for extension_method
/// </summary>
template <class _Callable>
extension_method(_Callable) -> extension_method<_Callable>;

/// <summary>
/// extension_method_with_arguments wraps a callable taking the subject followed by further arguments.
/// Calling it with the further arguments binds them after the subject, like std::bind_back,
/// and returns an extension_method: subject | extension(arguments...) calls callable(subject, arguments...).
/// The bound arguments are decay-copied into the returned extension, so pass owning types
/// (std::string rather than std::string_view) when the extension outlives the expression it is built in.
/// </summary>
/// <example>
/// <code>
/// inline constexpr extensions::extension_method_with_arguments starts_with{ [](std::string_view text, std::string_view prefix) noexcept
///	{
///		return text.starts_with(prefix);
///	} };
///
/// bool result = "hello"sv | starts_with("he");
/// </code>
/// </example>
template <class _Callable>
class [[nodiscard]] extension_method_with_arguments
{
public:
	constexpr explicit extension_method_with_arguments(_Callable callable) noexcept(std::is_nothrow_move_constructible_v<_Callable>)
		: _callable(std::move(callable))
	{
	}

	/// <summary>
	/// Binds the arguments after the subject and returns the extension_method to apply.
	/// </summary>
	template <class... _Arguments>
		requires std::copy_constructible<_Callable> && (std::constructible_from<std::decay_t<_Arguments>, _Arguments> && ...)
	[[nodiscard]] constexpr auto operator()(_Arguments&&... arguments) const
	{
		using bound_type = details::bound_extension<_Callable, std::decay_t<_Arguments>...>;
		return extension_method<bound_type>{
			bound_type{ _callable, std::tuple<std::decay_t<_Arguments>...>{ std::forward<_Arguments>(arguments)... } }
		};
	}

private:
	JANECEKVIT_NO_UNIQUE_ADDRESS _Callable _callable;
};

/// <summary>
/// User-defined deduction guide CTAD for extension_method_with_arguments
/// </summary>
template <class _Callable>
extension_method_with_arguments(_Callable) -> extension_method_with_arguments<_Callable>;

} // namespace janecekvit::extensions
