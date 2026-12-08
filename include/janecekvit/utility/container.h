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
#include <iterator>
#include <type_traits>

namespace janecekvit::utility
{
/// <summary>
/// Finds key in container and calls callback with the found value.
/// A container with a member find() uses it, others use std::find; a map passes the mapped value, which callback may modify.
/// </summary>
/// <returns>The result of callback, or a value-initialized result when key is not found.</returns>
template <class _Container, class _Key, class _Func>
constexpr decltype(auto) execute_on_container(
	_Container& container,
	const _Key& key,
	_Func&& callback)
{
	auto&& it = [&]()
	{
		if constexpr (constraints::is_foundable_v<_Container, _Key>)
			return container.find(key);
		else
			return std::find(container.begin(), container.end(), key);
	}();

	if constexpr (constraints::is_foundable_v<_Container, _Key> && constraints::is_pair_v<std::iter_value_t<decltype(it)>>)
	{
		if (it != container.end())
			return callback(it->second);

		if constexpr (!std::is_void_v<decltype(callback(it->second))>)
			return decltype(callback(it->second)){};
	}
	else
	{
		if (it != container.end())
			return callback(*it);

		if constexpr (!std::is_void_v<decltype(callback(*it))>)
			return decltype(callback(*it)){};
	}
}

} // namespace janecekvit::utility
