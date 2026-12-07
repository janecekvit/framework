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
/// generate sequence of integers from the input size N
/// </summary>
/// <example>
/// <code>
///
/// auto callback = [](auto&&... args) -> int
/// {
///		auto tt = std::forward_as_tuple(args...);
///		return std::get<0>(tt);
/// };
/// auto oResultGenerator = utility::tuple::generate<10>(callback);
/// </code>
/// </example>
template <char _N, typename _F>
[[nodiscard]] constexpr decltype(auto) generate(_F func)
{
	return details::generate(func, std::make_index_sequence<_N>{});
}

template <class _Stream, class... _Args>
auto& operator<<(_Stream& os, const std::tuple<_Args...>& t)
{
	std::apply([&os](auto&&... args)
		{
			((os << args), ...);
		},
		t);
	return os;
}

template <class... _Args>
std::stringstream print(const std::tuple<_Args...>& t, const std::string& delimiter)
{
	std::stringstream ssStream;
	std::apply([&ssStream, &delimiter](auto&&... args)
		{
			((ssStream << args << delimiter), ...);
		},
		t);
	return ssStream;
}

} // namespace janecekvit::utility::tuple
