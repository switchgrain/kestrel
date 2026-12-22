// Toolchain check: std::println from <print>.
#include <print>

int main() {
    std::println("{} {}", "probe", 23);
    return 0;
}
