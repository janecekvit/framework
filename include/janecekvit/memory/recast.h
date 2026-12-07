#pragma once

#include <concepts>
#include <memory>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace janecekvit::memory
{
/// <summary>
/// Method cast the _From type in std::unique_ptr to their inherited forms
/// </summary>
/// <typeparam name="_From">The type of the original pointer</typeparam>
/// <typeparam name="_To">The type of the target pointer</typeparam>
/// <param name="item">The unique pointer to be re-casted</param>
/// <returns>returns the re-casted memory-safe pointer</returns>
template <class _From, class _To>
[[nodiscard]] constexpr std::unique_ptr<_To> recast(std::unique_ptr<_From>&& item)
	requires(std::derived_from<_To, _From> || std::derived_from<_From, _To>) && (!std::is_same_v<_From, _To>)
{
	auto pTemp = dynamic_cast<_To*>(item.get());
	if (!pTemp)
		throw std::bad_cast{}; // throw exception if recast is not possible
	item.release();
	std::ignore = std::move(item);
	return std::unique_ptr<_To>(std::move(pTemp));
}

} // namespace janecekvit::memory
