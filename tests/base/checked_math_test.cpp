#include "base/base_tests.hpp"
#include "base/checked_math.hpp"
#include "support/check.hpp"

#include <limits>

namespace {

using kestrel::checked_multiply;
using kestrel::ErrorCode;
using kestrel::i64;
using kestrel::Result;

constexpr i64 MAX = std::numeric_limits<i64>::max();
constexpr i64 MIN = std::numeric_limits<i64>::min();

bool overflows(i64 left, i64 right) {
    const Result<i64> product = checked_multiply(left, right);
    return !product.has_value() && product.error().code == ErrorCode::overflow;
}

void products_that_fit_are_returned() {
    KESTREL_CHECK(checked_multiply(0, MAX) == 0);
    KESTREL_CHECK(checked_multiply(MIN, 0) == 0);
    KESTREL_CHECK(checked_multiply(40, 25) == 1000);
    KESTREL_CHECK(checked_multiply(-40, 25) == -1000);
    KESTREL_CHECK(checked_multiply(-40, -25) == 1000);

    // A 2^31 by 2^31 grid would have 2^62 cells, which still fits.
    KESTREL_CHECK(checked_multiply(i64{1} << 31, i64{1} << 31) == i64{1} << 62);
}

void the_limits_themselves_fit() {
    KESTREL_CHECK(checked_multiply(MAX, 1) == MAX);
    KESTREL_CHECK(checked_multiply(MIN, 1) == MIN);
    KESTREL_CHECK(checked_multiply(MAX, -1) == -MAX);
    KESTREL_CHECK(checked_multiply(-MAX, -1) == MAX); // the largest product of two negatives
    KESTREL_CHECK(checked_multiply(MIN / 2, 2) == MIN);
    KESTREL_CHECK(checked_multiply(2, MIN / 2) == MIN);
}

void products_outside_the_range_are_refused() {
    KESTREL_CHECK(overflows(MAX, 2));
    KESTREL_CHECK(overflows(MIN, 2));
    KESTREL_CHECK(overflows(MAX, -2));
    KESTREL_CHECK(overflows(MIN, -1)); // -MIN is one more than MAX
    KESTREL_CHECK(overflows(-1, MIN));
    KESTREL_CHECK(overflows(i64{1} << 32, i64{1} << 31));
    KESTREL_CHECK(overflows(-(i64{1} << 32), -(i64{1} << 31)));
}

void a_refusal_names_the_operands() {
    const Result<i64> product = checked_multiply(MAX, 2);
    KESTREL_CHECK(!product.has_value());
    if (!product.has_value()) {
        KESTREL_CHECK(product.error().message == "9223372036854775807 * 2 does not fit in 64 bits");
    }
}

} // namespace

void test_checked_math() {
    products_that_fit_are_returned();
    the_limits_themselves_fit();
    products_outside_the_range_are_refused();
    a_refusal_names_the_operands();
}
