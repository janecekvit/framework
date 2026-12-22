#pragma once
#include "janecekvit/compatibility/compiler_support.h"

#include <concepts>
#include <memory>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace janecekvit::memory
{
/// <summary>
/// Moves the ownership of the object to a std::unique_ptr of its base or derived type; an empty item gives an empty result.
/// Throws std::bad_cast when the object is not a _To; item then keeps the object.
/// </summary>
template <class _From, class _To>
[[nodiscard]] constexpr std::unique_ptr<_To> recast(std::unique_ptr<_From>&& item)
	requires(std::derived_from<_To, _From> || std::derived_from<_From, _To>) && (!std::is_same_v<_From, _To>) && requires(_From* source) { dynamic_cast<_To*>(source); }
{
	if (!item)
		return nullptr;

	auto* target = dynamic_cast<_To*>(item.get());
	if (!target)
		throw std::bad_cast{};

	std::ignore = item.release();
	return std::unique_ptr<_To>(target);
}

} // namespace janecekvit::memory
