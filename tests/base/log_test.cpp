#include "base/base_tests.hpp"
#include "base/log.hpp"
#include "support/check.hpp"

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <regex>
#include <source_location>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

namespace {

// A value whose formatter always throws, as the formatter of a broken or half-built object might.
struct Unformattable {
    bool throw_a_standard_exception = true;
};

} // namespace

template <>
struct std::formatter<Unformattable> {
    constexpr auto parse(std::format_parse_context& context) {
        return context.begin();
    }

    [[noreturn]] auto format(const Unformattable& value, std::format_context&) const -> std::format_context::iterator {
        if (value.throw_a_standard_exception) {
            throw std::runtime_error("the formatter failed");
        }
        throw 42; // not derived from std::exception
    }
};

namespace {

namespace log = kestrel::log;
using kestrel::ErrorCode;
using kestrel::Result;

// A new folder for one test, under the system's temporary folder, deleted when the test ends.
class TemporaryFolder {
public:
    explicit TemporaryFolder(std::string_view test_name) {
        // create_directory reports whether it made the folder, so a name already taken is never
        // adopted and then deleted.
        for (int attempt = 0; attempt < 100 && path_.empty(); attempt += 1) {
            const std::filesystem::path candidate =
                std::filesystem::temp_directory_path() /
                std::format("kestrel-{}-{}-{}", test_name, std::chrono::steady_clock::now().time_since_epoch().count(),
                            attempt);
            std::error_code ignored;
            if (std::filesystem::create_directory(candidate, ignored)) {
                path_ = candidate;
            }
        }
        KESTREL_CHECK(!path_.empty());
    }

    ~TemporaryFolder() {
        if (!path_.empty()) {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }
    }

    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

// The lines of a file. A file that cannot be read fails the test, so that it is never mistaken
// for an empty one.
std::vector<std::string> lines_of(const std::filesystem::path& path) {
    std::vector<std::string> lines;
    std::ifstream file(path);
    KESTREL_CHECK(file.is_open());
    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }
    KESTREL_CHECK(file.eof());
    return lines;
}

// The time at the start of a line, to the millisecond.
std::chrono::sys_time<std::chrono::milliseconds> time_of(const std::string& line) {
    std::chrono::sys_time<std::chrono::milliseconds> time;
    std::istringstream text(line.substr(0, 23));
    text >> std::chrono::parse("%F %T", time);
    KESTREL_CHECK(!text.fail());
    return time;
}

void a_line_has_time_level_thread_place_and_message() {
    const TemporaryFolder folder("log-line");
    const Result<std::filesystem::path> file = log::open_file(folder.path());
    KESTREL_CHECK(file.has_value() && *file == folder.path() / "kestrel.log");

    const std::source_location here = std::source_location::current();
    log::info("Opened {} with {} cells", "NORNE", 113344); // one line below `here`
    log::close_file();

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 1);
    if (lines.size() == 1) {
        KESTREL_CHECK(std::regex_search(lines[0], std::regex(R"(^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}Z )")));
        const std::string after_the_time = std::format("Z info    [{}] log_test.cpp:{} Opened NORNE with 113344 cells",
                                                       std::this_thread::get_id(), here.line() + 1);
        KESTREL_CHECK(lines[0].substr(23) == after_the_time);
    }
}

void the_time_on_a_line_is_utc() {
    const TemporaryFolder folder("log-utc");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());

    // system_clock counts UTC. A local time would be whole hours outside this interval on any
    // machine not set to UTC; on one that is, this test cannot tell the two apart.
    const auto before = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    log::info("now");
    const auto after = std::chrono::ceil<std::chrono::milliseconds>(std::chrono::system_clock::now());
    log::close_file();

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 1);
    if (lines.size() == 1) {
        const auto logged = time_of(lines[0]);
        KESTREL_CHECK(logged >= before && logged <= after);
    }
}

void a_line_can_be_read_as_soon_as_it_is_logged() {
    const TemporaryFolder folder("log-flush");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());
    log::info("already there");

    // Read while the log still has the file open: nothing has closed it to force the line out.
    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 1 && lines[0].ends_with(" already there"));
    log::close_file();
}

void a_line_that_cannot_be_formatted_becomes_an_error_line() {
    const TemporaryFolder folder("log-unformattable");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());
    log::info("value {}", Unformattable{.throw_a_standard_exception = true});
    log::info("value {}", Unformattable{.throw_a_standard_exception = false});
    log::info("after");
    log::close_file();

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 3);
    if (lines.size() == 3) {
        KESTREL_CHECK(lines[0].contains("Z error   [") &&
                      lines[0].ends_with(" A log line could not be formatted: the formatter failed"));
        KESTREL_CHECK(lines[1].contains("Z error   [") && lines[1].ends_with(" A log line could not be formatted"));
        KESTREL_CHECK(lines[2].contains("Z info    [") && lines[2].ends_with(" after"));
    }
}

void lines_below_the_minimum_level_are_dropped_unformatted() {
    const TemporaryFolder folder("log-level");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());

    KESTREL_CHECK(!log::is_enabled(log::Level::debug));
    log::debug("dropped");
    // Formatting this value would throw and leave an error line, so its absence shows that a
    // dropped line is never formatted.
    log::debug("dropped {}", Unformattable{});
    log::set_minimum_level(log::Level::debug);
    log::debug("kept");
    log::set_minimum_level(log::Level::error);
    log::warning("dropped");
    log::write(log::Level::warning, std::source_location::current(), "dropped when written directly");
    log::write(log::Level::error, std::source_location::current(), "kept when written directly");
    log::set_minimum_level(log::Level::info);
    log::warning("kept too");
    log::close_file();

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 3);
    if (lines.size() == 3) {
        KESTREL_CHECK(lines[0].contains("Z debug   [") && lines[0].ends_with(" kept"));
        KESTREL_CHECK(lines[1].contains("Z error   [") && lines[1].ends_with(" kept when written directly"));
        KESTREL_CHECK(lines[2].contains("Z warning [") && lines[2].ends_with(" kept too"));
    }
}

void a_missing_folder_is_created() {
    const TemporaryFolder folder("log-missing");
    const std::filesystem::path nested = folder.path() / "settings" / "logs";

    const Result<std::filesystem::path> file = log::open_file(nested);
    KESTREL_CHECK(file.has_value() && *file == nested / "kestrel.log");
    log::info("in a new folder");
    log::close_file();

    KESTREL_CHECK(lines_of(nested / "kestrel.log").size() == 1);
}

void each_run_keeps_the_one_before_it() {
    const TemporaryFolder folder("log-previous");
    for (const std::string_view run : {"first run", "second run", "third run"}) {
        KESTREL_CHECK(log::open_file(folder.path()).has_value());
        log::info("{}", run);
        log::close_file();
    }

    // The third run replaced a kestrel.previous.log that already existed.
    const std::vector<std::string> previous = lines_of(folder.path() / "kestrel.previous.log");
    const std::vector<std::string> current = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(previous.size() == 1 && previous[0].ends_with(" second run"));
    KESTREL_CHECK(current.size() == 1 && current[0].ends_with(" third run"));
}

bool has_a_fallback_name(const std::filesystem::path& file) {
    return std::regex_match(file.filename().string(), std::regex(R"(kestrel\.\d{8}T\d{6}\.\d{3}(-\d)?\.log)"));
}

void a_log_file_in_use_is_left_alone() {
    const TemporaryFolder folder("log-in-use");
    const std::filesystem::path in_use = folder.path() / "kestrel.log";

    // Stands for another running Kestrel: it holds kestrel.log open and has written to it.
    std::ofstream other_instance(in_use);
    other_instance << "the other instance's line\n";
    other_instance.flush();

    // Two calls in quick succession, as two more instances starting together would make. Each
    // gets a file of its own, even if both fall in the same millisecond.
    const Result<std::filesystem::path> second = log::open_file(folder.path());
    KESTREL_CHECK(second.has_value());
    if (second.has_value()) {
        KESTREL_CHECK(second->parent_path() == folder.path() && has_a_fallback_name(*second));
        log::info("the second instance's line");
    }
    const Result<std::filesystem::path> third = log::open_file(folder.path());
    KESTREL_CHECK(third.has_value());
    if (second.has_value() && third.has_value()) {
        KESTREL_CHECK(*third != *second && has_a_fallback_name(*third));
        log::info("the third instance's line");
        log::close_file();

        const std::vector<std::string> seconds = lines_of(*second);
        const std::vector<std::string> thirds = lines_of(*third);
        KESTREL_CHECK(seconds.size() == 1 && seconds[0].ends_with(" the second instance's line"));
        KESTREL_CHECK(thirds.size() == 1 && thirds[0].ends_with(" the third instance's line"));
    }
    log::close_file();

    other_instance.close();
    const std::vector<std::string> others = lines_of(in_use);
    KESTREL_CHECK(others.size() == 1 && others[0] == "the other instance's line");
    KESTREL_CHECK(!std::filesystem::exists(folder.path() / "kestrel.previous.log"));
}

void a_folder_named_like_the_log_file_is_left_alone() {
    const TemporaryFolder folder("log-not-a-file");
    const std::filesystem::path not_a_file = folder.path() / "kestrel.log";
    std::filesystem::create_directory(not_a_file);
    std::ofstream(not_a_file / "kept.txt") << "x";

    const Result<std::filesystem::path> file = log::open_file(folder.path());
    KESTREL_CHECK(file.has_value() && has_a_fallback_name(*file));
    log::close_file();

    KESTREL_CHECK(std::filesystem::exists(not_a_file / "kept.txt"));
    KESTREL_CHECK(!std::filesystem::exists(folder.path() / "kestrel.previous.log"));
}

void opening_twice_in_one_folder_makes_the_first_file_the_previous_one() {
    const TemporaryFolder folder("log-twice");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());
    log::info("first file");

    const Result<std::filesystem::path> second = log::open_file(folder.path());
    KESTREL_CHECK(second.has_value() && *second == folder.path() / "kestrel.log");
    log::info("second file");
    log::close_file();

    const std::vector<std::string> previous = lines_of(folder.path() / "kestrel.previous.log");
    const std::vector<std::string> current = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(previous.size() == 1 && previous[0].ends_with(" first file"));
    KESTREL_CHECK(current.size() == 1 && current[0].ends_with(" second file"));
}

void a_folder_that_cannot_be_created_is_an_io_error() {
    const TemporaryFolder good("log-good");
    const TemporaryFolder folder("log-refused");
    const std::filesystem::path not_a_folder = folder.path() / "a-file";
    std::ofstream(not_a_folder) << "x";

    KESTREL_CHECK(log::open_file(good.path()).has_value());
    log::info("before the refusal");

    // A name that is not ASCII: an error message built with path.string() would throw on it, on a
    // Windows whose code page lacks the character, instead of returning.
    const Result<std::filesystem::path> file = log::open_file(not_a_folder / std::filesystem::path(u8"\u4e95"));
    KESTREL_CHECK(!file.has_value());
    if (!file.has_value()) {
        KESTREL_CHECK(file.error().code == ErrorCode::io);
        KESTREL_CHECK(file.error().message.starts_with("Could not create the folder "));
        KESTREL_CHECK(file.error().message.contains("a-file"));
        KESTREL_CHECK(file.error().message.contains("\xE4\xBA\x95")); // the name, as UTF-8
        KESTREL_CHECK(file.error().message.contains(": error "));
    }

    // After a refusal no file is open: the earlier file gets nothing more, and logging still works.
    log::info("after the refusal");
    const std::vector<std::string> lines = lines_of(good.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 1 && lines[0].ends_with(" before the refusal"));
}

void a_closed_file_gets_nothing_more_and_is_let_go() {
    const TemporaryFolder folder("log-closed");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());
    log::info("before");
    log::close_file();
    log::info("after");
    log::close_file(); // closing twice is allowed

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == 1 && lines[0].ends_with(" before"));

    // Windows only renames a file that nothing has open.
    std::error_code failure;
    std::filesystem::rename(folder.path() / "kestrel.log", folder.path() / "renamed.log", failure);
    KESTREL_CHECK(!failure);
}

// This shows what a reader of the file relies on: every line whole, none lost, and each thread's
// lines in the order it wrote them. It does not show that the lock in the log is needed: with the
// lock removed it still passed, 40 runs of 40, when that was tried.
void threads_write_whole_lines_each_in_its_own_order() {
    constexpr std::size_t THREADS = 4;
    constexpr int LINES_EACH = 500;

    const TemporaryFolder folder("log-threads");
    KESTREL_CHECK(log::open_file(folder.path()).has_value());
    {
        std::vector<std::jthread> threads;
        for (std::size_t thread = 0; thread < THREADS; thread += 1) {
            threads.emplace_back([thread] {
                for (int line = 0; line < LINES_EACH; line += 1) {
                    log::info("thread {} line {}", thread, line);
                }
            });
        }
    } // every thread is joined here
    log::close_file();

    const std::vector<std::string> lines = lines_of(folder.path() / "kestrel.log");
    KESTREL_CHECK(lines.size() == THREADS * LINES_EACH);

    const std::regex whole_line(R"(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}Z info    \[\d+\] log_test\.cpp:\d+ )"
                                R"(thread (\d+) line (\d+))");
    std::vector<int> next_line(THREADS, 0);
    bool every_line_is_whole_and_in_order = true;
    for (const std::string& line : lines) {
        std::smatch match;
        if (!std::regex_match(line, match, whole_line)) {
            every_line_is_whole_and_in_order = false;
            break;
        }
        const std::size_t thread = std::stoul(match[1]);
        if (thread >= THREADS || std::stoi(match[2]) != next_line[thread]) {
            every_line_is_whole_and_in_order = false;
            break;
        }
        next_line[thread] += 1;
    }
    KESTREL_CHECK(every_line_is_whole_and_in_order);
    for (const int count : next_line) {
        KESTREL_CHECK(count == LINES_EACH);
    }
}

} // namespace

void test_log() {
    // The tests read the file; the console would only add thousands of lines to the test's output.
    // What reaches the console is therefore not tested here.
    log::set_console(false);

    a_line_has_time_level_thread_place_and_message();
    the_time_on_a_line_is_utc();
    a_line_can_be_read_as_soon_as_it_is_logged();
    a_line_that_cannot_be_formatted_becomes_an_error_line();
    lines_below_the_minimum_level_are_dropped_unformatted();
    a_missing_folder_is_created();
    each_run_keeps_the_one_before_it();
    a_log_file_in_use_is_left_alone();
    a_folder_named_like_the_log_file_is_left_alone();
    opening_twice_in_one_folder_makes_the_first_file_the_previous_one();
    a_folder_that_cannot_be_created_is_an_io_error();
    a_closed_file_gets_nothing_more_and_is_let_go();
    threads_write_whole_lines_each_in_its_own_order();

    log::set_console(true);
}
