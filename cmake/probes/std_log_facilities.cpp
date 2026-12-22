// Toolchain check: what the log relies on beyond the other probes. Creating a file only if it
// does not exist, formatting a thread's identifier and a time to the millisecond, and printing a
// whole UTF-8 line to a console in one piece.
#include <chrono>
#include <format>
#include <fstream>
#include <print>
#include <string>
#include <thread>

int main() {
    const std::ofstream file("probe-never-created.txt", std::ios::in | std::ios::noreplace);
    const auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    const std::string line = std::format("{:%F %T} [{}]\n", now, std::this_thread::get_id());
    std::vprint_unicode_buffered(stderr, "{}", std::make_format_args(line));
    return file.is_open() ? 1 : 0;
}
