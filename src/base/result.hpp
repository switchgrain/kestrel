#pragma once

// How a function reports an expected failure: it returns Result<T>, which holds either the value
// or an Error. Declare every such function [[nodiscard]]; the build rejects a discarded result.

#include <expected>
#include <string>

namespace kestrel {

// What kind of failure occurred. A caller branches on this, never on the message text.
enum class ErrorCode {
    overflow,
    io,
    invalid_argument,
    platform, // the operating system, the window system or the GPU refused a request
};

struct Error {
    ErrorCode code;
    std::string message; // for a person reading a log or a dialog; includes the offending values
};

template <typename T>
using Result = std::expected<T, Error>;

} // namespace kestrel
