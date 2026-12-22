#include "app/app_tests.hpp"
#include "app/arguments.hpp"
#include "support/check.hpp"

#include <initializer_list>
#include <optional>
#include <string_view>
#include <vector>

namespace {

using kestrel::ErrorCode;
using kestrel::Result;
using kestrel::app::Arguments;
using kestrel::app::parse_arguments;
namespace log = kestrel::log;

Result<Arguments> parse(std::initializer_list<std::string_view> arguments) {
    const std::vector<std::string_view> list(arguments);
    return parse_arguments(list);
}

// True when `arguments` are refused as invalid with exactly this explanation.
bool refused(std::initializer_list<std::string_view> arguments, std::string_view explanation) {
    const Result<Arguments> parsed = parse(arguments);
    return !parsed.has_value() && parsed.error().code == ErrorCode::invalid_argument &&
           parsed.error().message == explanation;
}

void no_arguments_give_the_defaults() {
    const Result<Arguments> parsed = parse({});
    KESTREL_CHECK(parsed.has_value());
    if (parsed.has_value()) {
        KESTREL_CHECK(parsed->log_level == log::Level::info);
        KESTREL_CHECK(!parsed->settings_folder.has_value());
        KESTREL_CHECK(!parsed->frames.has_value());
    }
}

bool is_all_three(const Result<Arguments>& parsed) {
    return parsed.has_value() && parsed->log_level == log::Level::debug &&
           parsed->settings_folder == std::filesystem::path("some/folder") && parsed->frames == 3;
}

void the_arguments_are_read_in_either_order() {
    KESTREL_CHECK(is_all_three(parse({"--frames", "3", "--settings-folder", "some/folder", "--log-level", "debug"})));
    KESTREL_CHECK(is_all_three(parse({"--log-level", "debug", "--settings-folder", "some/folder", "--frames", "3"})));
}

void each_level_has_its_name() {
    const auto level_of = [](std::string_view name) -> std::optional<log::Level> {
        const Result<Arguments> parsed = parse({"--log-level", name});
        return parsed.has_value() ? std::optional(parsed->log_level) : std::nullopt;
    };
    KESTREL_CHECK(level_of("debug") == log::Level::debug);
    KESTREL_CHECK(level_of("info") == log::Level::info);
    KESTREL_CHECK(level_of("warning") == log::Level::warning);
    KESTREL_CHECK(level_of("error") == log::Level::error);
}

void a_settings_folder_is_read_as_utf8() {
    const Result<Arguments> parsed = parse({"--settings-folder", "\xE4\xBA\x95"}); // one character, U+4E95
    KESTREL_CHECK(parsed.has_value());
    if (parsed.has_value()) {
        KESTREL_CHECK(parsed->settings_folder == std::filesystem::path(u8"\u4e95"));
    }
    KESTREL_CHECK(refused({"--settings-folder", "\xFF\xFE"}, "--settings-folder is not valid UTF-8 text"));
    KESTREL_CHECK(refused({"--settings-folder", ""}, "--settings-folder needs a folder, not an empty text"));
}

void the_frame_count_has_limits() {
    const auto frames_of = [](std::string_view count) -> std::optional<int> {
        const Result<Arguments> parsed = parse({"--frames", count});
        return parsed.has_value() ? parsed->frames : std::nullopt;
    };
    KESTREL_CHECK(frames_of("1") == 1);
    KESTREL_CHECK(frames_of("1000000") == 1000000);
    KESTREL_CHECK(refused({"--frames", "0"}, "--frames 0 is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", "1000001"}, "--frames 1000001 is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", "-1"}, "--frames -1 is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", "+1"}, "--frames +1 is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", "3x"}, "--frames 3x is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", ""}, "--frames  is not a whole number from 1 to 1000000"));
    KESTREL_CHECK(refused({"--frames", "99999999999999999999"},
                          "--frames 99999999999999999999 is not a whole number from 1 to 1000000"));
}

void what_is_not_understood_is_refused() {
    KESTREL_CHECK(refused({"--no-such-argument"}, "Kestrel has no argument --no-such-argument"));
    KESTREL_CHECK(refused({"model.egrid"}, "Kestrel has no argument model.egrid"));
    KESTREL_CHECK(refused({"--log-level", "loud"}, "--log-level loud is not debug, info, warning or error"));
    KESTREL_CHECK(refused({"--log-level", "Debug"}, "--log-level Debug is not debug, info, warning or error"));
}

void each_theme_has_its_name() {
    const auto theme_of = [](std::string_view name) -> std::optional<kestrel::ui::Theme> {
        const Result<Arguments> parsed = parse({"--theme", name});
        return parsed.has_value() ? parsed->theme : std::nullopt;
    };
    KESTREL_CHECK(theme_of("dark") == kestrel::ui::Theme::dark);
    KESTREL_CHECK(theme_of("light") == kestrel::ui::Theme::light);
    KESTREL_CHECK(refused({"--theme", "Dark"}, "--theme Dark is not dark or light"));
    KESTREL_CHECK(refused({"--theme", "dark", "--theme", "light"}, "--theme is given twice"));

    const Result<Arguments> absent = parse({});
    KESTREL_CHECK(absent.has_value() && !absent->theme.has_value());
}

void headless_takes_no_value() {
    const Result<Arguments> absent = parse({});
    KESTREL_CHECK(absent.has_value() && !absent->headless);

    // What follows --headless is the next argument, not its value.
    const Result<Arguments> parsed = parse({"--headless", "--log-level", "debug"});
    KESTREL_CHECK(parsed.has_value() && parsed->headless && parsed->log_level == log::Level::debug);
    const Result<Arguments> last = parse({"--log-level", "debug", "--headless"});
    KESTREL_CHECK(last.has_value() && last->headless);

    KESTREL_CHECK(refused({"--headless", "yes"}, "Kestrel has no argument yes"));
    KESTREL_CHECK(refused({"--headless", "--headless"}, "--headless is given twice"));
    KESTREL_CHECK(refused({"--frames", "--headless"}, "--frames needs a value after it, not --headless"));
}

void a_missing_value_is_refused() {
    KESTREL_CHECK(refused({"--frames"}, "--frames needs a value after it"));
    KESTREL_CHECK(refused({"--log-level", "debug", "--settings-folder"}, "--settings-folder needs a value after it"));

    // A forgotten value must not swallow the next argument as if it were the value.
    KESTREL_CHECK(refused({"--frames", "1", "--settings-folder", "--frames"},
                          "--settings-folder needs a value after it, not --frames"));
    KESTREL_CHECK(
        refused({"--settings-folder", "--frames", "3"}, "--settings-folder needs a value after it, not --frames"));
    KESTREL_CHECK(refused({"--log-level", "--frames", "3"}, "--log-level needs a value after it, not --frames"));
}

void an_argument_given_twice_is_refused() {
    KESTREL_CHECK(refused({"--frames", "1", "--frames", "2"}, "--frames is given twice"));
    KESTREL_CHECK(refused({"--log-level", "info", "--log-level", "info"}, "--log-level is given twice"));
    KESTREL_CHECK(refused({"--settings-folder", "a", "--settings-folder", "b"}, "--settings-folder is given twice"));
}

} // namespace

void test_arguments() {
    no_arguments_give_the_defaults();
    the_arguments_are_read_in_either_order();
    each_level_has_its_name();
    a_settings_folder_is_read_as_utf8();
    the_frame_count_has_limits();
    what_is_not_understood_is_refused();
    each_theme_has_its_name();
    headless_takes_no_value();
    a_missing_value_is_refused();
    an_argument_given_twice_is_refused();
}
