#pragma once
/*
Licensed under the MIT License <http://opensource.org/licenses/MIT>.
Copyright (c) 2024 Vit Janecek. All rights reserved.

cloneable.h
Purpose:	header file contains clone pattern mechanism

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
*/

#include <memory>
#include <utility>

namespace janecekvit::memory
{

template <class _T, class _Base = void>
class cloneable;

/// <summary>
/// Interface of the clone pattern, the base of a hierarchy: struct shape : cloneable<shape>.
/// clone() returns a copy of the object owned by a std::unique_ptr.
/// </summary>
template <class _T>
class cloneable<_T, void>
{
public:
	cloneable() = default;
	cloneable(const cloneable&) = default;
	cloneable(cloneable&&) noexcept = default;
	cloneable& operator=(const cloneable&) = default;
	cloneable& operator=(cloneable&&) noexcept = default;
	virtual ~cloneable() = default;

	[[nodiscard]] virtual std::unique_ptr<_T> clone() const = 0;
};

/// <summary>
/// A class of the hierarchy: struct circle : cloneable<circle, shape>. It derives from _Base and implements clone() with the copy constructor of _T.
/// A class derived from _T derives through cloneable again, or its clone is only a _T.
/// </summary>
template <class _T, class _Base>
class cloneable : public _Base
{
public:
	using _Base::_Base;

	[[nodiscard]] decltype(std::declval<const _Base&>().clone()) clone() const override
	{
		return std::make_unique<_T>(static_cast<const _T&>(*this));
	}
};

} // namespace janecekvit::memory
