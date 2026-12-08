#pragma once

#include <cstddef>

namespace janecekvit::utility
{
/// <summary>
/// Compile-time factorial of _N, read through the value member.
/// </summary>
template <std::size_t _N>
struct factorial
{
	static constexpr std::size_t value = _N * factorial<_N - 1>::value;
};

template <>
struct factorial<0>
{
	static constexpr std::size_t value = 1;
};

} // namespace janecekvit::utility
