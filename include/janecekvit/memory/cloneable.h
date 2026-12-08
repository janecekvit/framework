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

namespace janecekvit::memory
{

/// <summary>
/// Interface of the clone pattern: clone() returns a copy of the object owned by a std::unique_ptr.
/// </summary>
template <class _T>
class cloneable
{
public:
	virtual ~cloneable() = default;

	virtual std::unique_ptr<_T> clone() const = 0;
};

} // namespace janecekvit::memory
