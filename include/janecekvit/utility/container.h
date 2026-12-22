/*
Copyright (c) 2020 Vit Janecek. All rights reserved.

container.h
Purpose:	header file contains algorithms implemented over stl containers

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.13 07/11/2019
*/

#pragma once

#include "janecekvit/constraints/constraints.h"

#include <algorithm>
#include <concepts>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

namespace janecekvit::utility
{
namespace details
{
template <class _Container, class _Key>
[[nodiscard]] constexpr auto find_in_container(_Container& container, const _Key& key)
{
	if constexpr (constraints::is_foundable_v<_Container, _Key>)
		return container.find(key);
	else
		return std::find(container.begin(), container.end(), key);
}

template <class _Container, class _Key, class _Position>
[[nodiscard]] constexpr decltype(auto) found_value(const _Position& position)
{
	if constexpr (constraints::is_foundable_v<_Container, _Key> && constraints::is_pair_v<std::iter_value_t<_Position>> && requires { typename std::remove_cvref_t<_Container>::mapped_type; })
		return (position->second);
	else
		return *position;
}

template <class _Container, class _Key>
concept searchable = constraints::is_foundable_v<_Container, _Key> || (std::ranges::common_range<_Container> && requires(_Container& container, const _Key& key) {
	{ *container.begin() == key } -> std::convertible_to<bool>;
	container.end();
});

template <class _Container, class _Key>
using found_value_t = decltype(found_value<_Container, _Key>(std::declval<decltype(find_in_container(std::declval<_Container&>(), std::declval<const _Key&>()))>()));

template <class _Func, class _Container, class _Key>
concept found_value_callback = std::invocable<_Func, found_value_t<_Container, _Key>> && (std::is_void_v<std::invoke_result_t<_Func, found_value_t<_Container, _Key>>> || std::constructible_from<std::remove_cvref_t<std::invoke_result_t<_Func, found_value_t<_Container, _Key>>>, std::invoke_result_t<_Func, found_value_t<_Container, _Key>>>);
} // namespace details

/// <summary>
/// Finds key in container and calls callback with the found value.
/// A container with a member find() uses it, others use std::find; a map passes the mapped value, which callback may modify.
/// </summary>
/// <returns>The result of callback, or a value-initialized result when key is not found.</returns>
template <class _Container, class _Key, class _Func>
constexpr auto execute_on_container(
	_Container& container,
	const _Key& key,
	_Func&& callback)
{
	auto&& position = details::find_in_container(container, key);
	if (position != container.end())
		return callback(details::found_value<_Container, _Key>(position));

	if constexpr (!std::is_void_v<decltype(callback(details::found_value<_Container, _Key>(position)))>)
		return std::remove_cvref_t<decltype(callback(details::found_value<_Container, _Key>(position)))>{};
}

/// <summary>
/// Finds key in container like execute_on_container and calls callback with the found value.
/// </summary>
/// <returns>
/// An optional with the result of callback, empty when key is not found; for a callback that returns void, whether key was found.
/// </returns>
template <std::ranges::range _Container, class _Key, class _Func>
	requires details::searchable<_Container, _Key> && details::found_value_callback<_Func, _Container, _Key>
[[nodiscard]] constexpr auto try_execute_on_container(
	_Container& container,
	const _Key& key,
	_Func&& callback)
{
	using result_type = std::invoke_result_t<_Func, details::found_value_t<_Container, _Key>>;
	const auto position = details::find_in_container(container, key);

	if constexpr (std::is_void_v<result_type>)
	{
		if (position == container.end())
			return false;

		std::invoke(std::forward<_Func>(callback), details::found_value<_Container, _Key>(position));
		return true;
	}
	else
	{
		std::optional<std::remove_cvref_t<result_type>> result;
		if (position != container.end())
			result.emplace(std::invoke(std::forward<_Func>(callback), details::found_value<_Container, _Key>(position)));

		return result;
	}
}

} // namespace janecekvit::utility
