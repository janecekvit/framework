#pragma once

#include <cstddef>
#include <functional>

namespace janecekvit::utility
{
/// <summary>
/// The std::hash of value; ends the recursion of the variadic overload.
/// </summary>
template <class _T>
constexpr size_t hash_combine(const _T& value)
{
	return std::hash<_T>{}(value);
}

/// <summary>
/// Combines the std::hash values of all arguments into one hash, in the manner of boost::hash_combine; the order of the arguments matters.
/// </summary>
template <class _T, class... _Args>
constexpr size_t hash_combine(const _T& value, const _Args&... args)
{
	const constexpr size_t seedPrefix = 0x9e3779b9;
	const constexpr size_t seedShiftLeft = 6;
	const constexpr size_t seedShiftRight = 2;
	size_t uSeed = hash_combine(args...);
	uSeed ^= std::hash<_T>{}(value) + seedPrefix + (uSeed << seedShiftLeft) + (uSeed >> seedShiftRight);
	return uSeed;
}

} // namespace janecekvit::utility
