// Toolchain check: what the log relies on beyond the other probes. Creating a file only if it
// does not exist, and formatting a thread's identifier and a time to the millisecond.
#include <chrono>
#include <format>
#include <fstream>
#include <string>
#include <thread>

int main() {
    const std::ofstream file("probe-never-created.txt", std::ios::in | std::ios::noreplace);
    const auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    const std::string line = std::format("{:%F %T} [{}]\n", now, std::this_thread::get_id());
    return (file.is_open() || line.empty()) ? 1 : 0;
}
