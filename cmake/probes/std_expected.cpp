// Toolchain check: std::expected with a struct error, and its monadic operations.
#include <expected>
#include <string>

struct Error {
    int code = 0;
    std::string message;
};

[[nodiscard]] static std::expected<int, Error> half(int value) {
    if (value % 2 != 0) {
        return std::unexpected(Error{1, "odd"});
    }
    return value / 2;
}

int main() {
    const std::expected<int, Error> quarter = half(8).and_then(half);
    const std::expected<int, Error> refused = half(3);
    return (quarter.has_value() && *quarter == 2 && !refused.has_value() && refused.error().code == 1) ? 0 : 1;
}
