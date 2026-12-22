#include "base/base_tests.hpp"

#include "support/check.hpp"

int main() {
    test_checked_math();
    test_defer();
    test_log();
    return kestrel::test::exit_code();
}
