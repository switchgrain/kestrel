#pragma once

// The command line of kestrel.exe.
//
//   --log-level LEVEL        debug, info, warning or error; info if absent
//   --theme THEME            dark or light; the theme of the last run if absent
//   --settings-folder PATH   use PATH for the settings and the log, not the user's settings folder
//   --frames N               exit with success after N turns of the event loop, or sooner if the
//                            window is closed; for tests
//   --headless               start with no window and no GPU; --theme and --frames then do nothing

#include "base/log.hpp"
#include "base/result.hpp"
#include "ui/tokens.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

namespace kestrel::app {

struct Arguments {
    log::Level log_level = log::Level::info;
    std::optional<ui::Theme> theme;                       // absent: the theme of the last run
    std::optional<std::filesystem::path> settings_folder; // absent: the user's settings folder
    std::optional<int> frames;                            // absent: run until the window is closed
    bool headless = false;
};

// Reads the arguments after the program's name; each is UTF-8 text.
//
// Fails with ErrorCode::invalid_argument, naming the argument, for one that is not listed above,
// one given twice, one whose value is missing or begins with "--", a level or theme that does not exist,
// a folder that is empty or not valid UTF-8, and a frame count that is not a whole number from 1
// to 1,000,000.
[[nodiscard]] Result<Arguments> parse_arguments(std::span<const std::string_view> arguments);

} // namespace kestrel::app
