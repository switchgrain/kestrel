#pragma once

// Kestrel's log: one for the whole process, usable from any thread, with no set-up needed.
//
//     KESTREL_INFO("Opened {} with {} cells", grid_name, cell_count);
//
// Every line goes to the console (stderr). After open_file it also goes to a file. Each line is
// handed to the operating system before the call returns, so the last lines before Kestrel
// crashes are in the file. A power cut can still lose them.
//
// A line looks like this; the time is UTC:
//
//     2026-12-22 11:26:51.123Z info    [18244] grid_reader.cpp:88 Opened NORNE.EGRID with 113344 cells
//
// A call builds its line, then takes the log's lock and sends the line to each destination, on
// the calling thread. That is right for events; it is too slow for something that happens once
// per cell. A message is one line of UTF-8 text.
//
// A file that cannot be written to is reported once on stderr and tried again at the next line.
//
// Do not log before main starts or after it returns: every thread that logs must have finished
// by then, and no constructor or destructor of a global object may log.

#include "base/result.hpp"

#include <filesystem>
#include <format>
#include <string_view>

namespace kestrel::log {

enum class Level {
    debug,
    info,
    warning,
    error,
};

// Lines below `level` are dropped. The level is info until changed.
void set_minimum_level(Level level);
[[nodiscard]] bool is_enabled(Level level);

// The console is on at start.
void set_console(bool enabled);

// Starts writing to `folder`/kestrel.log as well, creating the folder if needed, and returns the
// file's path. The previous run's file is kept as kestrel.previous.log.
//
// This process never writes to a log file that it did not create, and moves nothing but a file.
// If kestrel.log cannot be moved aside, because another running Kestrel has it open or it is a
// folder, or another process creates it first, this process writes to kestrel.<UTC time>.log in
// the same folder. Those files are never cleaned up.
//
// A file opened by an earlier call is closed first.
//
// Fails with ErrorCode::io, naming the path, when the folder or the file cannot be created. No
// file is open afterwards.
[[nodiscard]] Result<std::filesystem::path> open_file(const std::filesystem::path& folder);

// Safe to call when no file is open.
void close_file();

// Writes one line if `level` is enabled. `source_file` and `source_line` say where the call is.
// Use the macros below, which fill those in.
void write(Level level, const char* source_file, int source_line, std::string_view message);

} // namespace kestrel::log

// These are macros so that a line whose level is switched off costs one comparison: its arguments
// are not evaluated and its message is not built. A function could record the caller's file and
// line, but it would always evaluate its arguments. The message is a std::format string and its
// arguments; a mistake in it is a compile error.
#define KESTREL_LOG(level, ...)                                                                                        \
    do {                                                                                                               \
        if (::kestrel::log::is_enabled(level)) {                                                                       \
            ::kestrel::log::write(level, __FILE__, __LINE__, std::format(__VA_ARGS__));                                \
        }                                                                                                              \
    } while (false)

#define KESTREL_DEBUG(...) KESTREL_LOG(::kestrel::log::Level::debug, __VA_ARGS__)
#define KESTREL_INFO(...) KESTREL_LOG(::kestrel::log::Level::info, __VA_ARGS__)
#define KESTREL_WARNING(...) KESTREL_LOG(::kestrel::log::Level::warning, __VA_ARGS__)
#define KESTREL_ERROR(...) KESTREL_LOG(::kestrel::log::Level::error, __VA_ARGS__)
