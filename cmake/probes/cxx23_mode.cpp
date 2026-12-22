// Toolchain check: the compiler is in ISO C++23 mode, neither an older standard nor a preview of
// the next one.
static_assert(__cplusplus == 202302L, "first-party code must be compiled as C++23");

int main() {
    return 0;
}
