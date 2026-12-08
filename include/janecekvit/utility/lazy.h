#pragma once

#include "janecekvit/constraints/constraints.h"

namespace janecekvit::utility
{
/// <summary>
/// Stores a callable with its arguments and calls it only when invoked.
/// </summary>
template <class _Ret, class... _Args>
class lazy_action final
{
public:
	template <class _F, std::enable_if_t<std::is_invocable_v<_F, _Args...>, int> = 0>
	lazy_action(_F&& evulator, _Args&&... args)
		: _evaluator(std::forward<_F>(evulator))
		, _arguments(std::forward<_Args>(args)...)
	{
	}

	/// <summary>
	/// Calls the callable with these arguments instead of the stored ones.
	/// </summary>
	template <class... _AltArgs>
		requires std::is_same_v<std::tuple<_AltArgs...>, std::tuple<_Args...>> && std::is_invocable_v<std::function<_Ret(_Args...)>, _AltArgs...>
	[[nodiscard]] _Ret operator()(_AltArgs&&... args) const // -> std::invoke_result_t<_F, _Args...>
	{
		return std::invoke(_evaluator, std::forward<_AltArgs>(args)...);
	}

	/// <summary>
	/// Calls the callable with the stored arguments.
	/// </summary>
	[[nodiscard]] _Ret operator()() const // -> std::invoke_result_t<_F, _Args...>
	{
		return std::apply(_evaluator, _arguments);
	}

private:
	const std::function<_Ret(_Args...)> _evaluator{};
	std::tuple<_Args...> _arguments;
};

/// <summary>
/// Creates a lazy_action that stores callback and the arguments; the result type is deduced from callback.
/// </summary>
template <class _F, class... _Args>
	requires std::is_invocable_v<_F, _Args...>
[[nodiscard]] decltype(auto) make_lazy(_F&& callback, _Args&&... args)
{
	return lazy_action<std::invoke_result_t<_F, _Args...>, _Args...>{ std::forward<_F>(callback), std::forward<_Args>(args)... };
}

} // namespace janecekvit::utility
