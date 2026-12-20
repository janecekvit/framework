#pragma once

#include "janecekvit/storage/type_map.h"

namespace janecekvit::storage
{
template <class...>
using heterogeneous_container [[deprecated("use type_map")]] = type_map;
} // namespace janecekvit::storage
