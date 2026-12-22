#include "base/log.hpp"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <mutex>
#include <print>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

namespace kestrel::log {

namespace {

// Lines below this level are dropped. It stands apart from State so that checking it needs no
// lock and cannot fail: it is a constant-initialised atomic, ready before any code runs.
constinit std::atomic<Level> minimum_level = Level::info;

// Everything else the log owns. There is one, created the first time a line is written or a
// setting changed, and destroyed when the process exits; the file closes then if close_file was
// not called. `mutex` guards every field after it, and the order of lines.
struct State {
    std::mutex mutex;
    bool console = true;
    bool console_is_failing = false; // the last write to the console failed, and the file has been told
    std::ofstream file;
    bool file_is_failing = false; // the last write to the file failed, and stderr has been told
};

State& state() {
    static State instance;
    return instance;
}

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
std::string_view file_name(const std::source_location& where) {
    const std::string_view path = where.file_name();
    const std::size_t last_separator = path.find_last_of("/\\");
    return last_separator == std::string_view::npos ? path : path.substr(last_separator + 1);
}

auto now_to_the_millisecond() {
    return std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
}

// A path as UTF-8 text, for a message. path.string() converts to the Windows code page instead,
// and throws for a character that code page lacks. A Windows path may also hold text that is not
// valid Unicode at all, which no conversion can show.
std::string utf8(const std::filesystem::path& path) {
    try {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    } catch (const std::exception&) {
        return "(a path that is not valid Unicode)";
    }
}

// The number identifies the failure whatever the language of Windows; the text after it is the
// system's own and, on a Windows that is not English, may not be UTF-8.
Error io_error(std::string_view action, const std::filesystem::path& path, const std::error_code& reason) {
    return Error{ErrorCode::io,
                 std::format("Could not {} {}: error {}, {}", action, utf8(path), reason.value(), reason.message())};
}

// Creates `path` for writing, and fails if anything of that name already exists. Creating the
// file is what makes it this process's own: of two processes that try at once, one fails.
// `failure` is set to the reason when the returned stream is not open.
std::ofstream create_new_file(const std::filesystem::path& path, std::error_code& failure) {
    errno = 0;
    std::ofstream file(path, std::ios::out | std::ios::noreplace);
    failure = file.is_open() ? std::error_code() : std::error_code(errno, std::generic_category());
    return file;
}

// What the log falls back on when it cannot write a line: a fixed text straight to stderr.
void report_on_stderr(const char* text) noexcept {
    std::fputs(text, stderr);
}

// The two destinations fail separately: a console that cannot be written to, a closed pipe for
// instance, must not stop the line reaching a healthy file, and the other way round. Each reports
// its failure once, to the other destination, and is tried again at the next line.

void write_to_console(State& log, const std::string& line) noexcept {
    if (!log.console) {
        return;
    }
    try {
        // This call shows UTF-8 text correctly in a Windows console, which fputs does not, and
        // hands the console the whole line at once, so a character is never split between writes.
        std::vprint_unicode_buffered(stderr, "{}", std::make_format_args(line));
        log.console_is_failing = false;
    } catch (...) {
        if (!log.console_is_failing && log.file.is_open()) {
            log.file << "kestrel log: writing to the console failed; console lines are being lost\n";
        }
        log.console_is_failing = true;
    }
}

void write_to_file(State& log, const std::string& line) noexcept {
    if (!log.file.is_open()) {
        return;
    }
    log.file << line;
    log.file.flush();
    if (!log.file.fail()) {
        log.file_is_failing = false;
        return;
    }
    // A stream that has failed ignores every later write until its state is cleared.
    if (!log.file_is_failing) {
        report_on_stderr("kestrel log: writing to the log file failed; lines are being lost\n");
    }
    log.file_is_failing = true;
    log.file.clear();
}

// Writes a line that has already passed the level check.
void emit(Level level, const std::source_location& where, std::string_view message) noexcept {
    // Building the line allocates and creating the state can too, so either can throw. The log
    // reports that on stderr and returns: it must never bring the program down.
    try {
        // The line is built before the lock is taken, so threads only queue for the writes themselves.
        const std::string line =
            std::format("{:%F %T}Z {:<7} [{}] {}:{} {}\n", now_to_the_millisecond(), level_name(level),
                        std::this_thread::get_id(), file_name(where), where.line(), message);

        State& log = state();
        const std::scoped_lock lock(log.mutex);
        write_to_console(log, line);
        write_to_file(log, line);
    } catch (...) {
        report_on_stderr("kestrel log: a line could not be written\n");
    }
}

} // namespace

void set_minimum_level(Level level) noexcept {
    minimum_level.store(level);
}

bool is_enabled(Level level) noexcept {
    return level >= minimum_level.load();
}

void set_console(bool enabled) {
    State& log = state();
    const std::scoped_lock lock(log.mutex);
    log.console = enabled;
}

Result<std::filesystem::path> open_file(const std::filesystem::path& folder) {
    State& log = state();
    const std::scoped_lock lock(log.mutex);

    // Close the file of an earlier call first, whatever happens next: it would block its own
    // rename below, and after a failure the log is documented not to write to a file.
    if (log.file.is_open()) {
        log.file.close();
    }
    log.file.clear();
    log.file_is_failing = false;

    std::error_code failure;
    std::filesystem::create_directories(folder, failure);
    if (failure) {
        return std::unexpected(io_error("create the folder", folder, failure));
    }

    // Move the last run's file aside. The streams this log opens do not let another process rename
    // the file while it is open, so a refused rename means kestrel.log may belong to a running
    // Kestrel and must be left as it is. Something of that name that is not a file, a folder for
    // instance, is not a log and is left alone too. On a first run there is nothing to move.
    std::filesystem::path path = folder / "kestrel.log";
    const std::filesystem::file_status existing = std::filesystem::symlink_status(path, failure);
    bool the_name_is_free = existing.type() == std::filesystem::file_type::not_found;
    if (std::filesystem::is_regular_file(existing)) {
        std::filesystem::rename(path, folder / "kestrel.previous.log", failure);
        the_name_is_free = !failure;
    }

    std::ofstream file;
    if (the_name_is_free) {
        file = create_new_file(path, failure);
    }

    // The name was not free, or another process created kestrel.log between the rename and the
    // line above. This run writes beside it under a name of its own: the time, and a number after
    // it in the unlikely case that another process chose the same millisecond.
    constexpr int MAX_ATTEMPTS = 10;
    const std::string time = std::format("{:%Y%m%dT%H%M%S}", now_to_the_millisecond());
    for (int attempt = 0; attempt < MAX_ATTEMPTS && !file.is_open(); attempt += 1) {
        const std::string suffix = attempt == 0 ? std::string() : std::format("-{}", attempt);
        path = folder / std::format("kestrel.{}{}.log", time, suffix);
        file = create_new_file(path, failure);
    }
    if (!file.is_open()) {
        return std::unexpected(io_error("create the log file", path, failure));
    }

    log.file = std::move(file);
    return path;
}

void close_file() {
    State& log = state();
    const std::scoped_lock lock(log.mutex);
    if (log.file.is_open()) {
        log.file.close();
    }
    log.file.clear();
}

void write(Level level, const std::source_location& where, std::string_view message) noexcept {
    if (is_enabled(level)) {
        emit(level, where, message);
    }
}

void write_formatted(Level level, const std::source_location& where, std::string_view format,
                     std::format_args args) noexcept {
    if (!is_enabled(level)) {
        return;
    }

    // A formatter may throw anything. The line is then an error line saying so, with the
    // formatter's own explanation when it gave one and there is memory to add it.
    constexpr std::string_view COULD_NOT_FORMAT = "A log line could not be formatted";
    std::string message;
    bool formatted = false;
    try {
        message = std::vformat(format, args);
        formatted = true;
    } catch (const std::exception& failure) {
        try {
            message = std::format("{}: {}", COULD_NOT_FORMAT, failure.what());
        } catch (...) {
            message.clear();
        }
    } catch (...) {
        message.clear();
    }

    if (formatted) {
        emit(level, where, message);
    } else {
        emit(Level::error, where, message.empty() ? COULD_NOT_FORMAT : std::string_view(message));
    }
}

} // namespace kestrel::log
