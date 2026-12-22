#include "app/app_tests.hpp"
#include "app/settings.hpp"
#include "base/log.hpp"
#include "support/check.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace {

using kestrel::app::parse_settings;
using kestrel::app::read_text_file;
using kestrel::app::Settings;
using kestrel::app::settings_text;
using kestrel::app::write_text_file;
using kestrel::ui::Theme;

void each_theme_is_read() {
    KESTREL_CHECK(parse_settings("theme = dark\n").theme == Theme::dark);
    KESTREL_CHECK(parse_settings("theme = light\n").theme == Theme::light);

    // Spaces, Windows' line ends and a missing last line end make no difference.
    KESTREL_CHECK(parse_settings("theme=light").theme == Theme::light);
    KESTREL_CHECK(parse_settings("\r\n  theme\t=  light  \r\n\r\n").theme == Theme::light);
}

void what_is_absent_or_not_understood_keeps_the_default() {
    KESTREL_CHECK(parse_settings("").theme == Theme::dark);
    KESTREL_CHECK(parse_settings("theme = Light\n").theme == Theme::dark);
    KESTREL_CHECK(parse_settings("theme\n").theme == Theme::dark);
    KESTREL_CHECK(parse_settings("= light\n").theme == Theme::dark);

    // A line that is not understood does not lose the lines round it.
    KESTREL_CHECK(parse_settings("colour = red\ntheme = light\nno equals sign\n").theme == Theme::light);
}

void what_is_written_is_read_back() {
    for (const Theme theme : {Theme::dark, Theme::light}) {
        KESTREL_CHECK(parse_settings(settings_text(Settings{.theme = theme})).theme == theme);
    }
}

// In the system's temporary folder; the name has a character outside ASCII.
void a_file_is_written_replaced_and_read() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / u8"kestrel-settings-test-井";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::filesystem::path file = folder / "settings.txt";

    KESTREL_CHECK(!read_text_file(file).has_value());

    write_text_file(file, "first\r\n");
    KESTREL_CHECK(read_text_file(file) == std::optional<std::string>("first\r\n"));
    write_text_file(file, "second");
    KESTREL_CHECK(read_text_file(file) == std::optional<std::string>("second"));

    // Nothing is left beside it.
    KESTREL_CHECK(std::distance(std::filesystem::directory_iterator(folder), {}) == 1);

    // A file cannot be written inside a folder that does not exist.
    const std::filesystem::path nowhere = folder / "no such folder" / "settings.txt";
    write_text_file(nowhere, "text");
    KESTREL_CHECK(!read_text_file(nowhere).has_value());

    std::filesystem::remove_all(folder);
}

} // namespace

void test_settings() {
    // The warnings these tests cause on purpose would only clutter the test's output.
    kestrel::log::set_console(false);
    each_theme_is_read();
    what_is_absent_or_not_understood_keeps_the_default();
    what_is_written_is_read_back();
    a_file_is_written_replaced_and_read();
    kestrel::log::set_console(true);
}
