#pragma once
#include "janecekvit/constraints/constraints.h"

#include <concepts>
#include <exception>
#include <functional>
#include <type_traits>
#include <utility>

namespace janecekvit::utility
{

/// <summary>
/// Calls the callback when the scope ends. The destructor swallows every exception the callback throws;
/// a std::exception goes to the exception callback first when one is set.
/// </summary>
template <class _F, class _E = constraints::default_exception_callback>
	requires std::invocable<_F&>
class [[nodiscard]] final_action final
{
public:
	final_action(const final_action&) = delete;
	final_action(final_action&&) = delete;
	final_action& operator=(const final_action&) = delete;
	final_action& operator=(final_action&&) = delete;

	final_action(_F&& callback)
		: _callback(std::forward<_F>(callback))
	{
	}

	final_action(_F&& callback, _E&& exception_callback)
		requires(std::is_invocable_v<_E&, const std::exception&>)
		: _callback(std::forward<_F>(callback))
		, _exception_callback(std::forward<_E>(exception_callback))
	{
	}

	~final_action()
	{
		try
		{
			static_cast<void>(std::invoke(_callback));
		}
		catch (const std::exception& error)
		{
			if constexpr (!std::is_same_v<_E, constraints::default_exception_callback>)
			{
				try
				{
					static_cast<void>(std::invoke(_exception_callback, error));
				}
				catch (...)
				{
				}
			}
		}
		catch (...)
		{
		}
	}

private:
	_F _callback{};
	_E _exception_callback{};
};

template <class _F>
	requires std::invocable<_F&>
final_action(_F&&)
	-> final_action<_F, constraints::default_exception_callback>;

template <class _F, class _E>
	requires std::invocable<_F&> && std::invocable<_E&, const std::exception&>
final_action(_F&&, _E&&)
	-> final_action<_F, _E>;

/// <summary>
/// Creates a final_action that calls callback when the scope ends.
/// </summary>
template <class _F>
	requires std::invocable<_F&>
[[nodiscard]] decltype(auto) make_finally(_F&& callback)
{
	return final_action<_F>{ std::forward<_F>(callback) };
}

/// <summary>
/// Creates a final_action that calls callback when the scope ends and passes a std::exception it throws to exception_callback.
/// </summary>
template <class _F, class _E>
	requires std::invocable<_F&> && std::invocable<_E&, const std::exception&>
[[nodiscard]] decltype(auto) make_finally(_F&& callback, _E&& exception_callback)
{
	return final_action<_F, _E>{ std::forward<_F>(callback), std::forward<_E>(exception_callback) };
}

} // namespace janecekvit::utility
