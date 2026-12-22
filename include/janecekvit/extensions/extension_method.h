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
#include <ranges>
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
/// True for extension_method and extension_method_with_arguments. Such types are never a subject of operator |,
/// so extension1 | extension2 always composes.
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
	template <class _Subject>
	using first_result = std::invoke_result_t<const _First&, _Subject>;

	template <class _Subject>
	using second_result = std::invoke_result_t<const _Second&, first_result<_Subject>>;

	template <class _Subject>
	static constexpr bool _may_dangle = !std::is_reference_v<first_result<_Subject>> && !std::is_pointer_v<first_result<_Subject>> && !std::ranges::borrowed_range<first_result<_Subject>>;

	template <class _Subject>
	using result_type = std::conditional_t<_may_dangle<_Subject>, std::remove_cvref_t<second_result<_Subject>>, second_result<_Subject>>;

public:
	constexpr composed_extension(_First first, _Second second) noexcept(std::is_nothrow_move_constructible_v<_First> && std::is_nothrow_move_constructible_v<_Second>)
		: _first(std::move(first))
		, _second(std::move(second))
	{
	}

	template <class _Subject>
		requires std::same_as<result_type<_Subject>, second_result<_Subject>> || std::convertible_to<second_result<_Subject>, result_type<_Subject>>
	constexpr auto operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _First&, _Subject> && std::is_nothrow_invocable_v<const _Second&, first_result<_Subject>> && (std::is_same_v<result_type<_Subject>, second_result<_Subject>> || std::is_nothrow_convertible_v<second_result<_Subject>, result_type<_Subject>>))
		-> result_type<_Subject>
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
/// Wraps a callable taking the subject as its only argument: subject | extension calls callable(subject).
/// Also a function object, so it serves as a std::ranges predicate or projection.
/// </summary>
template <class _Callable>
class [[nodiscard]] extension_method
{
public:
	constexpr explicit extension_method(_Callable callable) noexcept(std::is_nothrow_move_constructible_v<_Callable>)
		: _callable(std::move(callable))
	{
	}

	template <class _Subject>
		requires std::invocable<const _Callable&, _Subject>
	constexpr decltype(auto) operator()(_Subject&& subject) const noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject>)
	{
		return std::invoke(_callable, std::forward<_Subject>(subject));
	}

	template <class _Subject>
		requires(!is_extension_method_v<std::remove_cvref_t<_Subject>>) && std::invocable<const _Callable&, _Subject>
	friend constexpr decltype(auto) operator|(_Subject&& subject, const extension_method& extension) noexcept(std::is_nothrow_invocable_v<const _Callable&, _Subject>)
	{
		return std::invoke(extension._callable, std::forward<_Subject>(subject));
	}

	template <class _Other>
	[[nodiscard]] friend constexpr auto operator|(extension_method first, extension_method<_Other> second)
	{
		return extension_method<details::composed_extension<extension_method, extension_method<_Other>>>{
			{ std::move(first), std::move(second) }
		};
	}

	[[nodiscard]] friend constexpr auto operator!(extension_method predicate)
	{
		return extension_method<details::negated_predicate<extension_method>>{ details::negated_predicate<extension_method>{ std::move(predicate) } };
	}

	/// <summary>
	/// Builds a predicate that holds when both predicates hold; the second one is applied only when the first one holds.
	/// Operator | binds tighter than &&: write subject | (first && second).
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
	/// Operator | binds tighter than ||: write subject | (first || second).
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

template <class _Callable>
extension_method(_Callable) -> extension_method<_Callable>;

/// <summary>
/// Wraps a callable taking the subject followed by further arguments: subject | extension(arguments...)
/// calls callable(subject, arguments...).
/// </summary>
template <class _Callable>
class [[nodiscard]] extension_method_with_arguments
{
public:
	constexpr explicit extension_method_with_arguments(_Callable callable) noexcept(std::is_nothrow_move_constructible_v<_Callable>)
		: _callable(std::move(callable))
	{
	}

	/// <summary>
	/// Binds the arguments after the subject, like std::bind_back, and returns the extension_method to apply.
	/// The arguments are decay-copied, so pass owning types (std::string, not std::string_view)
	/// when the extension outlives the expression it is built in.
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

template <class _Callable>
extension_method_with_arguments(_Callable) -> extension_method_with_arguments<_Callable>;

} // namespace janecekvit::extensions
