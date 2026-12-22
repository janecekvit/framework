#pragma once

#include <cstddef>
#include <functional>
#include <limits>

namespace janecekvit::utility
{
/// <summary>
/// The std::hash of value; ends the recursion of the variadic overload.
/// </summary>
template <class _T>
[[nodiscard]] constexpr std::size_t hash_combine(const _T& value)
{
	return std::hash<_T>{}(value);
}

/// <summary>
/// Combines the std::hash values of all arguments into one hash, in the manner of boost::hash_combine with the golden ratio as wide as std::size_t; the order of the arguments matters.
/// </summary>
template <class _T, class... _Args>
[[nodiscard]] constexpr std::size_t hash_combine(const _T& value, const _Args&... args)
{
	constexpr std::size_t golden_ratio = static_cast<std::size_t>(0x9e3779b97f4a7c15ULL >> (64 - std::numeric_limits<std::size_t>::digits));
	constexpr std::size_t shift_left = 6;
	constexpr std::size_t shift_right = 2;
	std::size_t seed = utility::hash_combine(args...);
	seed ^= std::hash<_T>{}(value) + golden_ratio + (seed << shift_left) + (seed >> shift_right);
	return seed;
}

} // namespace janecekvit::utility
