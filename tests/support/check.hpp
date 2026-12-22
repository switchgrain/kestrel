#pragma once

// The test harness: a check that records a failure and keeps going, and the exit code for main.
// A test executable is an ordinary program that CTest runs; it fails when its exit code is not 0.

#include <cstdio>
#include <print>
#include <source_location>
#include <string_view>

namespace kestrel::test {

// Tests run on one thread, so a plain counter is enough.
inline int failure_count = 0;

inline void check(bool passed, std::string_view expression,
                  std::source_location where = std::source_location::current()) {
    if (!passed) {
        failure_count += 1;
        std::println(stderr, "{}({}): check failed: {}", where.file_name(), where.line(), expression);
    }
}

// The value a test's main returns.
[[nodiscard]] inline int exit_code() {
    return failure_count == 0 ? 0 : 1;
}

} // namespace kestrel::test

#define KESTREL_CHECK(expression) ::kestrel::test::check(static_cast<bool>(expression), #expression)
