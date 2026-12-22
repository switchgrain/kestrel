#pragma once

// Kestrel from start-up to exit, given its command line.

#include <span>
#include <string_view>

namespace kestrel::app {

inline constexpr int EXIT_OK = 0;
inline constexpr int EXIT_FAILED = 1;        // something Kestrel needed could not be started
inline constexpr int EXIT_BAD_ARGUMENTS = 2; // the command line was refused; nothing was opened

// Runs Kestrel and returns its exit code. `arguments` are those after the program's name, as
// UTF-8. A failure is logged and becomes an exit code, including an exception derived from
// std::exception thrown anywhere inside. Logging that failure can itself throw if memory has run
// out; nothing catches that.
[[nodiscard]] int run(std::span<const std::string_view> arguments);

} // namespace kestrel::app
