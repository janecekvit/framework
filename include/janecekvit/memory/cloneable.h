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

/// <summary>
/// Interface of the clone pattern: clone() returns a copy of the object owned by a std::unique_ptr.
/// </summary>
template <class _T>
class cloneable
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
/// Implements clone() of _Base for _Derived with its copy constructor: struct circle : cloneable_as<circle, shape>.
/// A class derived from _Derived derives through cloneable_as again, or its clone is only a _Derived.
/// </summary>
template <class _Derived, class _Base>
	requires requires(const _Base& base) { base.clone(); }
class cloneable_as : public _Base
{
public:
	using _Base::_Base;

	[[nodiscard]] decltype(std::declval<const _Base&>().clone()) clone() const override
	{
		return std::make_unique<_Derived>(static_cast<const _Derived&>(*this));
	}
};

} // namespace janecekvit::memory
