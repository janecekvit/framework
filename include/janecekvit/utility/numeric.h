#pragma once

#include <cstddef>
#include <limits>

namespace janecekvit::utility
{
namespace details
{
[[nodiscard]] constexpr std::size_t largest_factorial_argument() noexcept
{
	std::size_t argument = 0;
	for (std::size_t value = 1; value <= std::numeric_limits<std::size_t>::max() / (argument + 1); value *= argument)
		argument++;

	return argument;
}
} // namespace details

/// <summary>
/// Compile-time factorial of _N, read through the value member. An _N whose factorial does not fit std::size_t does not compile.
/// </summary>
template <std::size_t _N>
	requires(_N <= details::largest_factorial_argument())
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
