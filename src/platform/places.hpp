#pragma once

// Where Kestrel keeps files outside a project.

#include "base/result.hpp"

#include <filesystem>

namespace kestrel::platform {

// The folder for this user's settings and log, created if it does not exist. On Windows it is
// %APPDATA%\Kestrel V2. The name differs from V1's folder, "Kestrel", so that the two never write
// to each other's files.
//
// Fails with ErrorCode::platform when the system has no such folder or it cannot be created.
[[nodiscard]] Result<std::filesystem::path> settings_folder();

} // namespace kestrel::platform
