#pragma once

// Integer arithmetic that reports overflow instead of wrapping around.
//
// Sizes read from files, such as a grid's nx * ny * nz, must go through these before they are
// used as a count or an allocation size. These functions only detect overflow: the caller checks
// first that each dimension is in its valid range, because two negative dimensions multiply to a
// positive count.

#include "base/result.hpp"
#include "base/types.hpp"

namespace kestrel {

// Returns left * right, or ErrorCode::overflow when the product does not fit in an i64.
[[nodiscard]] Result<i64> checked_multiply(i64 left, i64 right);

} // namespace kestrel
