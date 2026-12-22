#pragma once
#include "janecekvit/constraints/constraints.h"

#include <algorithm>
#include <cstddef>
#include <cwchar>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace janecekvit::utility::conversions
{
/// <summary>
/// Converts a wide string (UTF-16 or UTF-32, by the size of wchar_t) to UTF-8, independent of the locale.
/// </summary>
/// <returns>The UTF-8 text; an unpaired surrogate or an invalid code point becomes U+FFFD.</returns>
inline std::string to_string(std::wstring_view text)
{
	constexpr char32_t replacement = 0xFFFD;

	std::string result;
	result.reserve(text.size());
	for (std::size_t index = 0; index < text.size(); ++index)
	{
		auto code_point = static_cast<char32_t>(text[index]);
		if constexpr (sizeof(wchar_t) == sizeof(char16_t))
		{
			const bool is_high_surrogate = code_point >= 0xD800 && code_point <= 0xDBFF;
			if (is_high_surrogate && index + 1 < text.size())
			{
				const auto low_surrogate = static_cast<char32_t>(text[index + 1]);
				if (low_surrogate >= 0xDC00 && low_surrogate <= 0xDFFF)
				{
					code_point = 0x10000 + ((code_point - 0xD800) << 10) + (low_surrogate - 0xDC00);
					++index;
				}
			}
		}

		if (code_point > 0x10FFFF || (code_point >= 0xD800 && code_point <= 0xDFFF))
			code_point = replacement;

		if (code_point < 0x80)
		{
			result += static_cast<char>(code_point);
		}
		else if (code_point < 0x800)
		{
			result += static_cast<char>(0xC0 | (code_point >> 6));
			result += static_cast<char>(0x80 | (code_point & 0x3F));
		}
		else if (code_point < 0x10000)
		{
			result += static_cast<char>(0xE0 | (code_point >> 12));
			result += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
			result += static_cast<char>(0x80 | (code_point & 0x3F));
		}
		else
		{
			result += static_cast<char>(0xF0 | (code_point >> 18));
			result += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
			result += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
			result += static_cast<char>(0x80 | (code_point & 0x3F));
		}
	}

	return result;
}

/// <summary>
/// Converts UTF-8 text to a wide string (UTF-16 or UTF-32, by the size of wchar_t), independent of the locale.
/// </summary>
/// <returns>The wide text; a byte sequence that is not valid UTF-8 becomes U+FFFD.</returns>
inline std::wstring to_wstring(std::string_view text)
{
	constexpr char32_t replacement = 0xFFFD;

	std::wstring result;
	result.reserve(text.size());
	std::size_t index = 0;
	while (index < text.size())
	{
		const auto lead = static_cast<char32_t>(static_cast<unsigned char>(text[index]));
		++index;

		char32_t code_point = lead;
		std::size_t continuation_count = 0;
		char32_t second_minimum = 0x80;
		char32_t second_maximum = 0xBF;
		if (lead >= 0xC2 && lead <= 0xDF)
		{
			code_point = lead & 0x1F;
			continuation_count = 1;
		}
		else if (lead >= 0xE0 && lead <= 0xEF)
		{
			code_point = lead & 0x0F;
			continuation_count = 2;
			if (lead == 0xE0)
				second_minimum = 0xA0;
			if (lead == 0xED)
				second_maximum = 0x9F;
		}
		else if (lead >= 0xF0 && lead <= 0xF4)
		{
			code_point = lead & 0x07;
			continuation_count = 3;
			if (lead == 0xF0)
				second_minimum = 0x90;
			if (lead == 0xF4)
				second_maximum = 0x8F;
		}
		else if (lead >= 0x80)
		{
			code_point = replacement;
		}

		for (std::size_t position = 0; position < continuation_count; ++position)
		{
			const char32_t minimum = position == 0 ? second_minimum : 0x80;
			const char32_t maximum = position == 0 ? second_maximum : 0xBF;
			const char32_t continuation = index < text.size() ? static_cast<char32_t>(static_cast<unsigned char>(text[index])) : 0;
			if (continuation < minimum || continuation > maximum)
			{
				code_point = replacement;
				break;
			}

			code_point = (code_point << 6) | (continuation & 0x3F);
			++index;
		}

		if constexpr (sizeof(wchar_t) == sizeof(char16_t))
		{
			if (code_point > 0xFFFF)
			{
				result += static_cast<wchar_t>(0xD800 + ((code_point - 0x10000) >> 10));
				result += static_cast<wchar_t>(0xDC00 + ((code_point - 0x10000) & 0x3FF));
			}
			else
			{
				result += static_cast<wchar_t>(code_point);
			}
		}
		else
		{
			result += static_cast<wchar_t>(code_point);
		}
	}

	return result;
}

namespace details
{
inline std::string narrow_segment(const std::wstring& text)
{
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

inline std::wstring widen_segment(const std::string& text)
{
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

template <class _Result, class _Text, class _Convert>
_Result convert_segments(const _Text& text, _Convert convert)
{
	_Result result;
	for (std::size_t begin = 0; begin <= text.size(); ++begin)
	{
		const std::size_t end = (std::min)(text.find(typename _Text::value_type{}, begin), text.size());
		const _Result segment = convert(text.substr(begin, end - begin));
		if (segment.empty() && end != begin)
			return {};

		result += segment;
		if (end != text.size())
			result += typename _Result::value_type{};

		begin = end;
	}

	return result;
}
} // namespace details

/// <summary>
/// Converts a wide string to a multibyte string in the current C locale.
/// </summary>
/// <returns>The converted string, or an empty string when a character cannot be converted.</returns>
inline std::string to_locale_string(const std::wstring& text)
{
	return details::convert_segments<std::string>(text, details::narrow_segment);
}

/// <summary>
/// Converts a multibyte string in the current C locale to a wide string.
/// </summary>
/// <returns>The converted string, or an empty string when the input is not a valid multibyte sequence.</returns>
inline std::wstring to_locale_wstring(const std::string& text)
{
	return details::convert_segments<std::wstring>(text, details::widen_segment);
}

/// <summary>
/// Joins the items of the container, each converted to _String, with ", ".
/// </summary>
template <constraints::string_type _String, class _Container>
	requires constraints::is_container_v<_Container> && requires(const _Container& items, _String joined) {
		_String(*items.begin());
		joined += *items.begin();
	}
_String to_string(const _Container& container)
{
	auto item = container.begin();
	if (item == container.end())
		return {};

	_String joined(*item);
	while (++item != container.end())
	{
		joined += _String{ ',', ' ' };
		joined += *item;
	}

	return joined;
}

/// <summary>
/// Joins the items of the concurrent container with ", " under its shared lock.
/// </summary>
template <constraints::string_type _String, class _Container>
	requires constraints::is_concurrent_container_v<_Container> && requires(const _Container& items) { conversions::to_string<_String>(items.concurrent().get()); }
_String to_string(const _Container& container)
{
	return conversions::to_string<_String>(container.concurrent().get());
}

} // namespace janecekvit::utility::conversions
