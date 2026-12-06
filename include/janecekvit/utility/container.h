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
/// execute_on_container
/// Template method creates wrapper over each container that implements find method()
/// Method used input key to search value in container and calls callback with value as the parameter.
/// Template method deduce return type from callback's return type.
/// Implementation calls native find methods for this containers:
///		std::unordered_map, std::unordered_multimap, std::map and std::multimap returns iterator->second value, that CAN be modified by callback
///		std::set, std::unordered_set returns *iterator value, that CANNOT be modified by callback
/// Other containers use std::find() method and returns *iterator value
/// </summary>
/// <param name="container">The input container defined by begin() and end() iterators.</param>
/// <param name="key">The input key to search value in container.</param>
/// <param name="callback">The lambda/functor callback what is called when value was found in container.</param>
/// <returns>Deduced return type from callback's return type</returns>
/// <example>
/// <code>
///	std::unordered_map<int, int> mapInts;
///	mapInts.emplace(5, 10);
///	auto iResult = utility::execute_on_container(mapInts, 5, [](int &oResult)
///	{
///		oResult += 1;
///		return oResult;
///	});
/// </code>
/// </example>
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
