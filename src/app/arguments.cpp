#include "app/arguments.hpp"

#include <charconv>
#include <format>
#include <string>
#include <system_error>

namespace kestrel::app {

namespace {

Error refusal(const std::string& text) {
    return Error{ErrorCode::invalid_argument, text};
}

std::optional<log::Level> level_named(std::string_view name) {
    if (name == "debug") {
        return log::Level::debug;
    }
    if (name == "info") {
        return log::Level::info;
    }
    if (name == "warning") {
        return log::Level::warning;
    }
    if (name == "error") {
        return log::Level::error;
    }
    return std::nullopt;
}

// A whole number from 1 to 1,000,000 written in decimal digits, with nothing before or after it.
std::optional<int> frame_count(std::string_view text) {
    constexpr int MOST_FRAMES = 1'000'000;
    int count = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, count);
    if (result.ec != std::errc() || result.ptr != end || count < 1 || count > MOST_FRAMES) {
        return std::nullopt;
    }
    return count;
}

} // namespace

Result<Arguments> parse_arguments(std::span<const std::string_view> arguments) {
    Arguments parsed;
    bool has_log_level = false;

    for (std::size_t index = 0; index < arguments.size(); index += 1) {
        const std::string_view name = arguments[index];
        if (name == "--headless") {
            if (parsed.headless) {
                return std::unexpected(refusal("--headless is given twice"));
            }
            parsed.headless = true;
            continue;
        }
        if (name != "--log-level" && name != "--settings-folder" && name != "--frames" && name != "--theme") {
            return std::unexpected(refusal(std::format("Kestrel has no argument {}", name)));
        }

        // Every other argument takes one value, the next item.
        if (index + 1 == arguments.size()) {
            return std::unexpected(refusal(std::format("{} needs a value after it", name)));
        }
        index += 1;
        const std::string_view value = arguments[index];

        // A value that looks like an argument is far more likely a forgotten value than a folder
        // of that name, which can still be given as .\--name.
        if (value.starts_with("--")) {
            return std::unexpected(refusal(std::format("{} needs a value after it, not {}", name, value)));
        }

        if (name == "--log-level") {
            const std::optional<log::Level> level = level_named(value);
            if (has_log_level) {
                return std::unexpected(refusal("--log-level is given twice"));
            }
            if (!level) {
                return std::unexpected(
                    refusal(std::format("--log-level {} is not debug, info, warning or error", value)));
            }
            parsed.log_level = *level;
            has_log_level = true;
        } else if (name == "--theme") {
            if (parsed.theme) {
                return std::unexpected(refusal("--theme is given twice"));
            }
            if (value == "dark") {
                parsed.theme = ui::Theme::dark;
            } else if (value == "light") {
                parsed.theme = ui::Theme::light;
            } else {
                return std::unexpected(refusal(std::format("--theme {} is not dark or light", value)));
            }
        } else if (name == "--settings-folder") {
            if (parsed.settings_folder) {
                return std::unexpected(refusal("--settings-folder is given twice"));
            }
            if (value.empty()) {
                return std::unexpected(refusal("--settings-folder needs a folder, not an empty text"));
            }
            // The conversion throws for bytes that are not UTF-8.
            try {
                parsed.settings_folder = std::filesystem::path(std::u8string(value.begin(), value.end()));
            } catch (const std::system_error&) {
                return std::unexpected(refusal("--settings-folder is not valid UTF-8 text"));
            }
        } else {
            const std::optional<int> count = frame_count(value);
            if (parsed.frames) {
                return std::unexpected(refusal("--frames is given twice"));
            }
            if (!count) {
                return std::unexpected(
                    refusal(std::format("--frames {} is not a whole number from 1 to 1000000", value)));
            }
            parsed.frames = count;
        }
    }
    return parsed;
}

} // namespace kestrel::app
