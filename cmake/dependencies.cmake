# Every dependency of Kestrel: its version, where it comes from, its checksum, how it is built and
# any change Kestrel made to it. This file is the one record; third_party/README.md explains the
# rules for vendored code.
#
# Small libraries are vendored under third_party/. Large ones with a build system of their own are
# downloaded as a source archive, checked against the SHA-256 below, and built with Kestrel. The
# archive is kept in .downloads/ so that deleting build/ does not download it again.

include(FetchContent)

# --- Dear ImGui, docking branch: the user interface library. Vendored in third_party/imgui.
#
# Version:  v1.93.0-docking, the version V1 uses.
# Source:   https://github.com/ocornut/imgui/archive/refs/tags/v1.93.0-docking.zip
# SHA-256:  302ccb19cf6ff803ebc970b4f96d59c95dd3a32169453ad5c503cab67c057992
# Taken:    the core (imgui*.cpp, imgui*.h, imconfig.h, imstb_*.h), LICENSE.txt, and from backends/
#           the SDL3 platform backend and the SDL GPU renderer backend with its shaders.
# Changes:  none.
# Licence:  MIT (third_party/imgui/LICENSE.txt).

# --- SDL3: windows, input and the GPU device. Downloaded and built as SDL3.dll.
#
# Version:  3.4.18, the version V1 uses. V1 patches SDL to read GPU timestamps; Kestrel V2 builds it
#           unchanged. The owner reports that SDL 3.6 has timestamp queries of its own, which has not
#           been checked from this repository; the plan is to move to 3.6 when it is released.
# Source:   the release's source archive, below.
# SHA-256:  the checksum V1 recorded for the same archive.
# Changes:  none.
# Licence:  zlib (LICENSE.txt in the archive).
set(KESTREL_SDL_VERSION "3.4.18")
set(KESTREL_SDL_SHA256 "9cd42377704398796071b8597cd7e21da254a43bad98c4199739647adc13fa6f")

set(SDL_SHARED ON CACHE BOOL "Build SDL3.dll" FORCE)
set(SDL_STATIC OFF CACHE BOOL "No static SDL library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "No SDL test library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "No SDL tests" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "No SDL examples" FORCE)

# The archive is fetched here and not by FetchContent, which ignores DOWNLOAD_DIR and would download it
# again for every preset (CMake policy CMP0168). Nothing is fetched when the file already has this
# checksum; any other content is replaced, and a download that does not match stops the configure.
set(KESTREL_SDL_ARCHIVE "${PROJECT_SOURCE_DIR}/.downloads/SDL3-${KESTREL_SDL_VERSION}.zip")
file(DOWNLOAD
    "https://github.com/libsdl-org/SDL/releases/download/release-${KESTREL_SDL_VERSION}/SDL3-${KESTREL_SDL_VERSION}.zip"
    "${KESTREL_SDL_ARCHIVE}"
    EXPECTED_HASH "SHA256=${KESTREL_SDL_SHA256}"
)

FetchContent_Declare(SDL3
    URL "${KESTREL_SDL_ARCHIVE}"
    URL_HASH "SHA256=${KESTREL_SDL_SHA256}"
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SDL3)

# Dear ImGui has no build system; these are its source files and the two backends Kestrel uses.
add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_demo.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl3.cpp
    third_party/imgui/backends/imgui_impl_sdlgpu3.cpp
)
# SYSTEM: Kestrel's warning options do not apply to these headers where first-party code includes them.
target_include_directories(imgui SYSTEM PUBLIC third_party/imgui third_party/imgui/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3)
