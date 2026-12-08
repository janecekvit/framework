#pragma once
#include "janecekvit/constraints/constraints.h"

#include <cstddef>
#include <cwchar>
#include <iterator>
#include <numeric>
#include <string>
#include <vector>

namespace janecekvit::utility::conversions
{
/// <summary>
/// Converts a wide string to a multibyte string in the current C locale.
/// </summary>
/// <returns>The converted string, or an empty string when a character cannot be converted.</returns>
inline std::string to_string(const std::wstring& text)
{
	if (text.empty())
		return {};

#ifdef _WIN32
	std::mbstate_t state{};
	const wchar_t* source = text.data();
	std::size_t length = 0;
	if (wcsrtombs_s(&length, nullptr, 0, &source, 0, &state) != 0)
		return {};

	std::vector<char> buffer(length);

	state = std::mbstate_t{};
	source = text.data();
	wcsrtombs_s(&length, buffer.data(), buffer.size(), &source, buffer.size() - 1, &state);
	return std::string(buffer.data());
#else
	std::mbstate_t state{};
	const wchar_t* source = text.data();
	const std::size_t length = std::wcsrtombs(nullptr, &source, 0, &state);
	if (length == static_cast<std::size_t>(-1))
		return {};

	std::vector<char> buffer(length + 1);

	state = std::mbstate_t{};
	source = text.data();
	std::wcsrtombs(buffer.data(), &source, length, &state);
	return std::string(buffer.data(), length);
#endif
}

/// <summary>
/// Converts a multibyte string in the current C locale to a wide string.
/// </summary>
/// <returns>The converted string, or an empty string when the input is not a valid multibyte sequence.</returns>
inline std::wstring to_wstring(const std::string& text)
{
	if (text.empty())
		return {};

#ifdef _WIN32
	std::mbstate_t state{};
	const char* source = text.data();
	std::size_t length = 0;
	if (mbsrtowcs_s(&length, nullptr, 0, &source, 0, &state) != 0)
		return {};

	std::vector<wchar_t> buffer(length);

	state = std::mbstate_t{};
	source = text.data();
	mbsrtowcs_s(&length, buffer.data(), buffer.size(), &source, buffer.size() - 1, &state);
	return std::wstring(buffer.data());
#else
	std::mbstate_t state{};
	const char* source = text.data();
	const std::size_t length = std::mbsrtowcs(nullptr, &source, 0, &state);
	if (length == static_cast<std::size_t>(-1))
		return {};

	std::vector<wchar_t> buffer(length + 1);

	state = std::mbstate_t{};
	source = text.data();
	std::mbsrtowcs(buffer.data(), &source, length, &state);
	return std::wstring(buffer.data(), length);
#endif
}

/// <summary>
/// Joins the items of the container, each converted to _String, with ", ".
/// </summary>
template <constraints::string_type _String, class _Container>
	requires constraints::is_container_v<_Container>
_String to_string(const _Container& container)
{
	if (container.begin() == container.end())
		return {};

	return std::accumulate(std::next(container.begin()), container.end(), _String(*container.begin()), [](const auto& joined, const auto& item)
		{
			return joined + _String{ ',', ' ' } + item;
		});
}

/// <summary>
/// Joins the items of the concurrent container with ", " under its shared lock.
/// </summary>
template <constraints::string_type _String, class _Container>
	requires constraints::is_concurrent_container_v<_Container>
_String to_string(const _Container& container)
{
	return to_string<_String>(container.concurrent().get());
}

} // namespace janecekvit::utility::conversions
