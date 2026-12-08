#pragma once

#include <cstddef>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>

namespace janecekvit::utility::tuple
{
namespace details
{
template <typename _F, size_t... _Is>
constexpr auto generate(_F func, std::index_sequence<_Is...>)
{
	return std::make_tuple(func(_Is)...);
}

} // namespace details

/// <summary>
/// A std::tuple of generator(0), generator(1), ..., generator(_N - 1).
/// </summary>
template <char _N, typename _F>
[[nodiscard]] constexpr decltype(auto) generate(_F func)
{
	return details::generate(func, std::make_index_sequence<_N>{});
}

/// <summary>
/// Writes the elements of the tuple to the stream without a delimiter.
/// </summary>
template <class _Stream, class... _Args>
auto& operator<<(_Stream& stream, const std::tuple<_Args...>& values)
{
	std::apply([&stream](auto&&... elements)
		{
			((stream << elements), ...);
		},
		values);
	return stream;
}

/// <summary>
/// Writes each element of the tuple followed by the delimiter, the last one included.
/// </summary>
template <class... _Args>
std::stringstream print(const std::tuple<_Args...>& values, const std::string& delimiter)
{
	std::stringstream stream;
	std::apply([&stream, &delimiter](auto&&... elements)
		{
			((stream << elements << delimiter), ...);
		},
		values);
	return stream;
}

} // namespace janecekvit::utility::tuple
