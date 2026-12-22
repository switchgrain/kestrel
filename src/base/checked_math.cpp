#include "base/checked_math.hpp"

#include <format>
#include <limits>

namespace kestrel {

Result<i64> checked_multiply(i64 left, i64 right) {
    constexpr i64 MAX = std::numeric_limits<i64>::max();
    constexpr i64 MIN = std::numeric_limits<i64>::min();

    // Each branch compares against a quotient, so the test itself can never overflow. Integer
    // division truncates toward zero, which is the direction every comparison below needs.
    bool overflows = false;
    if (left > 0 && right > 0) {
        overflows = left > MAX / right;
    } else if (left > 0 && right < 0) {
        overflows = right < MIN / left;
    } else if (left < 0 && right > 0) {
        overflows = left < MIN / right;
    } else if (left < 0 && right < 0) {
        overflows = left < MAX / right;
    }

    if (overflows) {
        return std::unexpected(Error{ErrorCode::overflow, std::format("{} * {} does not fit in 64 bits", left, right)});
    }
    return left * right;
}

} // namespace kestrel
