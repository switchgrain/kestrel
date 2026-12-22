#include "app/settings.hpp"

#include "base/log.hpp"

#include <cstdint>
#include <fstream>
#include <system_error>

namespace kestrel::app {

namespace {

// `text` without the spaces, tabs and carriage returns at its two ends.
std::string_view trimmed(std::string_view text) {
    constexpr std::string_view BLANKS = " \t\r";
    const std::size_t first = text.find_first_not_of(BLANKS);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(BLANKS) - first + 1);
}

// A path as UTF-8 text, for a message. path.string() would convert to the Windows code page.
std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

} // namespace

Settings parse_settings(std::string_view text) {
    Settings settings;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view line = trimmed(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        if (line.empty()) {
            continue;
        }

        const std::size_t equals = line.find('=');
        const std::string_view name = trimmed(line.substr(0, equals));
        const std::string_view value = equals == std::string_view::npos ? "" : trimmed(line.substr(equals + 1));
        if (name == "theme" && value == "dark") {
            settings.theme = ui::Theme::dark;
        } else if (name == "theme" && value == "light") {
            settings.theme = ui::Theme::light;
        } else {
            KESTREL_WARNING("Skipped a line of the settings that is not understood: {}", line);
        }
    }
    return settings;
}

std::string settings_text(const Settings& settings) {
    return settings.theme == ui::Theme::light ? "theme = light\n" : "theme = dark\n";
}

std::optional<std::string> read_text_file(const std::filesystem::path& file) {
    std::error_code failure;
    if (!std::filesystem::exists(file, failure)) {
        return std::nullopt;
    }
    const std::uintmax_t size = std::filesystem::file_size(file, failure);

    // Binary: the bytes as they are, with no translation of line ends.
    std::ifstream stream(file, std::ios::binary);
    std::string text(failure ? 0 : size, '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (failure || stream.fail()) {
        KESTREL_WARNING("Could not read {}", utf8(file));
        return std::nullopt;
    }
    return text;
}

void write_text_file(const std::filesystem::path& file, std::string_view text) {
    std::filesystem::path beside = file;
    beside += ".new";

    std::ofstream stream(beside, std::ios::binary | std::ios::trunc);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.close();
    if (stream.fail()) {
        KESTREL_WARNING("Could not write {}", utf8(beside));
        return;
    }

    std::error_code failure;
    std::filesystem::rename(beside, file, failure);
    if (failure) {
        KESTREL_WARNING("Could not replace {}: {}", utf8(file), failure.message());
    }
}

} // namespace kestrel::app
