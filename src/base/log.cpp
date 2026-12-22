#include "base/log.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <print>
#include <string>
#include <system_error>
#include <thread>

namespace kestrel::log {

namespace {

// The log's state. `minimum_level` is read by every call without the lock; `mutex` guards the
// rest, and the order of lines.
std::atomic<Level> minimum_level = Level::info;
std::mutex mutex;
bool console = true;
std::ofstream file;
bool file_is_failing = false; // the last write to the file failed, and stderr has been told

std::string_view level_name(Level level) {
    switch (level) {
    case Level::debug:
        return "debug";
    case Level::info:
        return "info";
    case Level::warning:
        return "warning";
    case Level::error:
        return "error";
    }
    return "unknown";
}

// The compiler records a source file's full path, which names the machine that built Kestrel.
// A line shows the file's name only.
std::string_view name_without_folders(std::string_view path) {
    const std::size_t last_separator = path.find_last_of("/\\");
    return last_separator == std::string_view::npos ? path : path.substr(last_separator + 1);
}

auto now_to_the_millisecond() {
    return std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
}

// A path as UTF-8 text, for a message. path.string() would convert to the Windows code page.
std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

Error io_error(std::string_view action, const std::filesystem::path& path, std::string_view reason) {
    return Error{ErrorCode::io, std::format("Could not {} {}: {}", action, utf8(path), reason)};
}

} // namespace

void set_minimum_level(Level level) {
    minimum_level = level;
}

bool is_enabled(Level level) {
    return level >= minimum_level;
}

void set_console(bool enabled) {
    const std::scoped_lock lock(mutex);
    console = enabled;
}

Result<std::filesystem::path> open_file(const std::filesystem::path& folder) {
    const std::scoped_lock lock(mutex);

    // Close the file of an earlier call. clear() resets the stream after a failed write or a
    // close of a stream that was not open.
    file.close();
    file.clear();
    file_is_failing = false;

    std::error_code failure;
    std::filesystem::create_directories(folder, failure);
    if (failure) {
        return std::unexpected(io_error("create the folder", folder, failure.message()));
    }

    // Move the last run's file aside. Only a file is moved: a folder of that name is the user's,
    // not a log. Windows refuses to rename a file that another Kestrel has open, so a refusal
    // means kestrel.log is not ours to replace.
    std::filesystem::path path = folder / "kestrel.log";
    bool the_name_is_free = !std::filesystem::exists(path, failure);
    if (std::filesystem::is_regular_file(path, failure)) {
        std::filesystem::rename(path, folder / "kestrel.previous.log", failure);
        the_name_is_free = !failure;
    }

    // noreplace: create the file only if it does not exist. Of two Kestrels starting together,
    // only one can create kestrel.log; the other goes on to a name of its own.
    if (the_name_is_free) {
        file.open(path, std::ios::out | std::ios::noreplace);
    }
    if (!file.is_open()) {
        file.clear();
        path = folder / std::format("kestrel.{:%Y%m%dT%H%M%S}.log", now_to_the_millisecond());
        file.open(path, std::ios::out | std::ios::noreplace);
    }
    if (!file.is_open()) {
        file.clear();
        return std::unexpected(io_error("create the log file", path, "it could not be created"));
    }
    return path;
}

void close_file() {
    const std::scoped_lock lock(mutex);
    file.close();
    file.clear();
}

void write(Level level, const char* source_file, int source_line, std::string_view message) {
    if (!is_enabled(level)) {
        return;
    }

    // The line is built before the lock is taken, so threads only queue for the writes themselves.
    const std::string line =
        std::format("{:%F %T}Z {:<7} [{}] {}:{} {}\n", now_to_the_millisecond(), level_name(level),
                    std::this_thread::get_id(), name_without_folders(source_file), source_line, message);

    const std::scoped_lock lock(mutex);

    if (console) {
        // std::print shows UTF-8 text correctly in a Windows console, which fputs does not. It
        // throws if stderr cannot be written to, a closed pipe for instance. The console is a
        // convenience: losing it must not stop the line reaching the file or the program running.
        try {
            std::print(stderr, "{}", line);
        } catch (const std::system_error&) {
        }
    }

    if (file.is_open()) {
        file << line;
        file.flush();
        if (file.fail()) {
            // A stream that has failed ignores every later write until it is cleared. Clear it so
            // that the next line is tried, and say so once, not once per line.
            if (!file_is_failing) {
                std::fputs("kestrel log: writing to the log file failed; lines are being lost\n", stderr);
            }
            file_is_failing = true;
            file.clear();
        } else {
            file_is_failing = false;
        }
    }
}

} // namespace kestrel::log
