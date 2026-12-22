#include "app/app_tests.hpp"

#include "support/check.hpp"

int main() {
    test_arguments();
    test_settings();
    test_title_bar();
    return kestrel::test::exit_code();
}
