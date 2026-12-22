// Toolchain check: std::span over a container, with a read-only view and subspans.
#include <array>
#include <span>

[[nodiscard]] static double sum(std::span<const double> values) {
    double total = 0.0;
    for (const double value : values) {
        total += value;
    }
    return total;
}

int main() {
    const std::array<double, 4> values = {1.0, 2.0, 3.0, 4.0};
    const std::span<const double> view = values;
    return (sum(view.subspan(1, 2)) == 5.0) ? 0 : 1;
}
