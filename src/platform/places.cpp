#include "platform/places.hpp"

#include "base/defer.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <format>
#include <string>
#include <string_view>
#include <system_error>

namespace kestrel::platform {

Result<std::filesystem::path> settings_folder() {
    // SDL creates the folder and returns its path as UTF-8 text, which the caller frees. It needs
    // no SDL_Init first.
    char* folder = SDL_GetPrefPath(nullptr, "Kestrel V2");
    if (folder == nullptr) {
        return std::unexpected(Error{ErrorCode::platform,
                                     std::format("Could not find or create the settings folder: {}", SDL_GetError())});
    }
    KESTREL_DEFER { SDL_free(folder); };

    // Built from UTF-8 explicitly: a path built from plain char text is read in the Windows code page.
    const std::string_view text = folder;
    const std::filesystem::path path(std::u8string(text.begin(), text.end()));

    // SDL reports success when something of that name exists, even if it is a file.
    std::error_code ignored;
    if (!std::filesystem::is_directory(path, ignored)) {
        return std::unexpected(Error{ErrorCode::platform, std::format("The settings folder {} is not a folder", text)});
    }
    return path;
}

} // namespace kestrel::platform
