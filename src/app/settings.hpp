#pragma once

// What Kestrel remembers from one run to the next, in files in the settings folder:
//
//   settings.txt   lines of `name = value`; for now only `theme = dark` or `theme = light`
//   layout.ini     where the panes are docked, as text that Dear ImGui writes and reads
//
// Both are temporary shapes. The layout's file goes when Kestrel has docking of its own, and the
// settings' file is to be decided with the project's format.

#include "ui/tokens.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace kestrel::app {

struct Settings {
    ui::Theme theme = ui::Theme::dark;
};

// The settings in the text of a settings.txt. A setting that is absent keeps its default. A line
// that is not understood is skipped with a warning in the log: the file may have been edited by
// hand, and one bad line must not lose the rest.
[[nodiscard]] Settings parse_settings(std::string_view text);

// The text of a settings.txt that holds `settings`.
[[nodiscard]] std::string settings_text(const Settings& settings);

// The whole of a file, or nothing if it does not exist or cannot be read. A file that exists and
// cannot be read is logged as a warning.
[[nodiscard]] std::optional<std::string> read_text_file(const std::filesystem::path& file);

// Replaces `file` with `text`. The text is written beside the file and then moved over it, so
// that a Kestrel stopped half-way leaves the old file whole. A failure is logged as a warning and
// the old file stays.
void write_text_file(const std::filesystem::path& file, std::string_view text);

} // namespace kestrel::app
