#include "ui/ui_tests.hpp"

#include "support/check.hpp"

int main() {
    test_fonts();
    test_icons();
    test_theme();
    return kestrel::test::exit_code();
}
