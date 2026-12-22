// Toolchain check that must NOT compile: the result of a [[nodiscard]] function is discarded.
// MSVC reports warning C4834, which the first-party options turn into an error.
#include <expected>

[[nodiscard]] static std::expected<int, int> fallible() {
    return 1;
}

int main() {
    fallible();
    return 0;
}
