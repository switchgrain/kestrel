#pragma once

// Fixed-width number names used throughout Kestrel.
//
// Use them for stored and transmitted values and for documented domain indices. Use std::size_t
// for the size of a native container.

#include <cstdint>

namespace kestrel {

using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

using f32 = float;
using f64 = double;

static_assert(sizeof(f32) == 4 && sizeof(f64) == 8, "Kestrel requires 32-bit float and 64-bit double");

} // namespace kestrel
