#pragma once

// Kestrel's log: one for the whole process, usable from any thread, with no set-up needed.
//
//     log::info("Opened {} with {} cells", grid_name, cell_count);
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
// per cell.
//
// A message is one line of UTF-8 text. A line break inside it starts a line with no time or
// level before it.
//
// debug, info, warning, error and write never throw. A line that cannot be formatted becomes an
// error line saying so. The console and the file fail separately: one that cannot be written to
// is reported once to the other, and is tried again at the next line.
//
// The log is gone once the process starts destroying its static objects. Every thread that logs
// must have finished before main returns, and no destructor of a static object may log.

#include "base/result.hpp"

#include <concepts>
#include <filesystem>
#include <format>
#include <source_location>
#include <string_view>
#include <type_traits>

namespace kestrel::log {

enum class Level {
    debug,   // detail for someone following one piece of code
    info,    // what the program did
    warning, // something went wrong and the program carried on
    error,   // something the user asked for did not happen
};

// Lines below `level` are dropped before they are formatted. The level is info until changed.
void set_minimum_level(Level level) noexcept;
[[nodiscard]] bool is_enabled(Level level) noexcept;

// Turns the console destination on or off. It is on at start.
void set_console(bool enabled);

// Starts writing to `folder`/kestrel.log as well, creating the folder if needed, and returns the
// file's path. The previous run's file is kept as kestrel.previous.log.
//
// This process never writes to a log file that it did not create. If the last kestrel.log cannot
// be moved aside, because another running Kestrel has it open or because kestrel.previous.log is
// locked or read-only, or if another process creates kestrel.log first, or if kestrel.log is not
// a file, this process writes to kestrel.<UTC time>.log in the same folder, with -1 to -9 after
// the time if that name is taken too. Those files are never renamed or cleaned up.
//
// A file opened by an earlier call is closed first, so calling this twice for one folder makes
// the earlier kestrel.log the previous one.
//
// Fails with ErrorCode::io, naming the path and the system's error number, when the folder or
// the file cannot be created. No file is open afterwards; the console setting is unchanged.
[[nodiscard]] Result<std::filesystem::path> open_file(const std::filesystem::path& folder);

// Stops writing to the file and closes it. Does nothing if no file is open.
void close_file();

// Writes one line if `level` is enabled. `message` is the text after the source location; the
// functions below build it.
void write(Level level, const std::source_location& where, std::string_view message) noexcept;

// A format string together with the place in the source where it was written.
//
// A function cannot take both a variable number of arguments and a defaulted source location
// after them. Converting the string literal to this type at the call is the standard way round
// that: the conversion is where the default argument captures the caller's location. Being
// consteval, it also checks the format string against the argument types when compiling.
template <typename... Args>
struct FormatAt {
    std::format_string<Args...> text;
    std::source_location where;

    template <typename Text>
        requires std::convertible_to<const Text&, std::format_string<Args...>>
    consteval FormatAt(const Text& format_text, std::source_location location = std::source_location::current())
        : text(format_text), where(location) {}
};

// Formats and writes one line if `level` is enabled. A failure to format is itself written as an
// error line. Call the functions below instead: they check the format string when compiling.
void write_formatted(Level level, const std::source_location& where, std::string_view format,
                     std::format_args args) noexcept;

template <typename... Args>
void debug(FormatAt<std::type_identity_t<Args>...> format, Args&&... args) {
    write_formatted(Level::debug, format.where, format.text.get(), std::make_format_args(args...));
}

template <typename... Args>
void info(FormatAt<std::type_identity_t<Args>...> format, Args&&... args) {
    write_formatted(Level::info, format.where, format.text.get(), std::make_format_args(args...));
}

template <typename... Args>
void warning(FormatAt<std::type_identity_t<Args>...> format, Args&&... args) {
    write_formatted(Level::warning, format.where, format.text.get(), std::make_format_args(args...));
}

template <typename... Args>
void error(FormatAt<std::type_identity_t<Args>...> format, Args&&... args) {
    write_formatted(Level::error, format.where, format.text.get(), std::make_format_args(args...));
}

} // namespace kestrel::log
