#pragma once

#include <cstddef>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace janecekvit::utility::tuple
{
namespace details
{
template <typename _F, std::size_t... _Indexes>
constexpr auto generate([[maybe_unused]] _F& generator, std::index_sequence<_Indexes...>)
{
	return std::tuple<std::unwrap_ref_decay_t<decltype(generator(_Indexes))>...>{ generator(_Indexes)... };
}

} // namespace details

/// <summary>
/// A std::tuple of generator(0), generator(1), ..., generator(_N - 1).
/// </summary>
template <std::size_t _N, typename _F>
[[nodiscard]] constexpr decltype(auto) generate(_F generator)
{
	return details::generate(generator, std::make_index_sequence<_N>{});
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
