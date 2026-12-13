#pragma once

#include "janecekvit/constraints/constraints.h"

#include <concepts>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace janecekvit::utility
{
/// <summary>
/// Stores a callable with its arguments and calls it only when invoked. It holds the callable itself, so it allocates nothing.
/// </summary>
template <class _F, class... _Args>
class lazy_action final
{
public:
	template <class _Callable, class... _Values>
		requires(!std::same_as<std::remove_cvref_t<_Callable>, lazy_action>) && std::constructible_from<_F, _Callable> && std::constructible_from<std::tuple<_Args...>, _Values...>
	constexpr explicit lazy_action(_Callable&& evaluator, _Values&&... args)
		: _evaluator(std::forward<_Callable>(evaluator))
		, _arguments(std::forward<_Values>(args)...)
	{
	}

	/// <summary>
	/// Calls the callable with the stored arguments.
	/// </summary>
	[[nodiscard]] constexpr decltype(auto) operator()()
		requires std::is_invocable_v<_F&, std::add_lvalue_reference_t<_Args>...>
	{
		return std::apply(_evaluator, _arguments);
	}

	/// <summary>
	/// Calls the callable with the stored arguments.
	/// </summary>
	[[nodiscard]] constexpr decltype(auto) operator()() const
		requires std::is_invocable_v<const _F&, std::add_lvalue_reference_t<const _Args>...>
	{
		return std::apply(_evaluator, _arguments);
	}

	/// <summary>
	/// Calls the callable with these arguments instead of the stored ones.
	/// </summary>
	template <class... _Other>
		requires(sizeof...(_Other) > 0) && std::is_invocable_v<_F&, _Other...>
	[[nodiscard]] constexpr decltype(auto) operator()(_Other&&... args)
	{
		return std::invoke(_evaluator, std::forward<_Other>(args)...);
	}

	/// <summary>
	/// Calls the callable with these arguments instead of the stored ones.
	/// </summary>
	template <class... _Other>
		requires(sizeof...(_Other) > 0) && std::is_invocable_v<const _F&, _Other...>
	[[nodiscard]] constexpr decltype(auto) operator()(_Other&&... args) const
	{
		return std::invoke(_evaluator, std::forward<_Other>(args)...);
	}

private:
	_F _evaluator;
	std::tuple<_Args...> _arguments;
};

/// <summary>
/// Deduces the stored types like make_lazy: rvalue arguments by value, lvalue arguments by reference.
/// </summary>
template <class _F, class... _Args>
lazy_action(_F&&, _Args&&...) -> lazy_action<std::decay_t<_F>, _Args...>;

/// <summary>
/// Creates a lazy_action that stores callback and the arguments: rvalues by value, lvalues by reference, so the call sees their current value.
/// </summary>
template <class _F, class... _Args>
	requires std::is_invocable_v<std::decay_t<_F>&, _Args&...>
[[nodiscard]] constexpr auto make_lazy(_F&& callback, _Args&&... args)
{
	return lazy_action<std::decay_t<_F>, _Args...>(std::forward<_F>(callback), std::forward<_Args>(args)...);
}

} // namespace janecekvit::utility
