# Every dependency of Kestrel: its version, where it comes from, its checksum, how it is built and
# any change Kestrel made to it. This file is the one record; third_party/README.md explains the
# rules for vendored code.
#
# Small libraries are vendored under third_party/. Large ones with a build system of their own are
# downloaded as a source archive, checked against the SHA-256 below, and built with Kestrel. The
# archive is kept in .downloads/ so that deleting build/ does not download it again. Slang, a tool
# the build runs, is downloaded the same way as binaries.

include(FetchContent)

# --- Dear ImGui, docking branch: the user interface library. Vendored in third_party/imgui.
#
# Version:  v1.93.0-docking, the version V1 uses.
# Source:   https://github.com/ocornut/imgui/archive/refs/tags/v1.93.0-docking.zip
# SHA-256:  302ccb19cf6ff803ebc970b4f96d59c95dd3a32169453ad5c503cab67c057992
# Taken:    the core (imgui*.cpp, imgui*.h, imconfig.h, imstb_*.h), LICENSE.txt, from backends/ the
#           SDL3 platform backend and the SDL GPU renderer backend with its shaders, and from
#           misc/freetype/ the loader that draws text with FreeType.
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

# --- FreeType: draws the text. Downloaded and built as a static library.
#
# Dear ImGui's own rasteriser leaves small text soft; FreeType applies the fonts' hinting, as V1
# found for 13 px text.
#
# Version:  2.14.3, the version V1 uses.
# Source:   the release's source archive, below. Savannah, FreeType's own host, could not be
#           reached when this was pinned, so the checksum is of what SourceForge served and has
#           not been compared with a second source.
# Built:    without the optional parts that need libraries Kestrel does not have: bzip2 and
#           Brotli compression, PNG glyphs, HarfBuzz. FreeType keeps its own copy of zlib.
# Notices:  a Kestrel given to anyone must credit the FreeType Team in its documentation and keep
#           the notices of the parts of FreeType listed in its LICENSE.TXT. Nothing packages
#           these yet; that belongs to the release work.
# Changes:  none.
# Licence:  the FreeType Licence (LICENSE.TXT and docs/FTL.TXT in the archive), not the GPL.
set(KESTREL_FREETYPE_VERSION "2.14.3")
set(KESTREL_FREETYPE_SHA256 "36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f")

set(FT_DISABLE_ZLIB ON CACHE BOOL "Do not look for a zlib outside FreeType; it keeps its own copy" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "No bzip2-compressed fonts" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "No PNG glyphs" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "No HarfBuzz" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "No WOFF2 fonts" FORCE)

set(KESTREL_FREETYPE_ARCHIVE "${PROJECT_SOURCE_DIR}/.downloads/freetype-${KESTREL_FREETYPE_VERSION}.tar.xz")
file(DOWNLOAD
    "https://downloads.sourceforge.net/project/freetype/freetype2/${KESTREL_FREETYPE_VERSION}/freetype-${KESTREL_FREETYPE_VERSION}.tar.xz"
    "${KESTREL_FREETYPE_ARCHIVE}"
    EXPECTED_HASH "SHA256=${KESTREL_FREETYPE_SHA256}"
)

FetchContent_Declare(freetype
    URL "${KESTREL_FREETYPE_ARCHIVE}"
    URL_HASH "SHA256=${KESTREL_FREETYPE_SHA256}"
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(freetype)

# --- Slang: the shader compiler. Downloaded and run when building; nothing of it is in Kestrel.
#
# tools/shaders/generate.py runs slangc.exe to compile Kestrel's .slang files to SPIR-V for Vulkan
# and DXIL for Direct3D 12. For DXIL, Slang needs dxcompiler.dll and dxil.dll, which are taken
# from the Windows SDK the build already uses.
#
# Version:  2026.21, the version V1 uses.
# Source:   the release's Windows binaries, below. The checksum is of what GitHub served and has
#           not been compared with a second source; the files inside are the same as those V1
#           unpacked from its own download.
# Unpacked: once, into .downloads/, for every preset: it is 182 MB.
# Changes:  none.
# Licence:  Apache 2.0 with the LLVM exception (LICENSE in the archive). It is a build tool and
#           is not given out with Kestrel.
set(KESTREL_SLANG_VERSION "2026.21")
set(KESTREL_SLANG_SHA256 "4b6f509e73397175ed36a341beb7ad15f4fff5feaf5f6d95fecf896c0d86b8de")

set(KESTREL_SLANG_ARCHIVE "${PROJECT_SOURCE_DIR}/.downloads/slang-${KESTREL_SLANG_VERSION}-windows-x86_64.zip")
set(KESTREL_SLANG_FOLDER "${PROJECT_SOURCE_DIR}/.downloads/slang-${KESTREL_SLANG_VERSION}")
set(KESTREL_SLANGC "${KESTREL_SLANG_FOLDER}/bin/slangc.exe")
file(DOWNLOAD
    "https://github.com/shader-slang/slang/releases/download/v${KESTREL_SLANG_VERSION}/slang-${KESTREL_SLANG_VERSION}-windows-x86_64.zip"
    "${KESTREL_SLANG_ARCHIVE}"
    EXPECTED_HASH "SHA256=${KESTREL_SLANG_SHA256}"
)
if(NOT EXISTS "${KESTREL_SLANGC}")
    message(STATUS "Unpacking Slang ${KESTREL_SLANG_VERSION}")
    file(ARCHIVE_EXTRACT INPUT "${KESTREL_SLANG_ARCHIVE}" DESTINATION "${KESTREL_SLANG_FOLDER}")
endif()

# The folder of the Windows SDK's DXC. The build runs inside the Visual Studio environment
# (tools/with-msvc.cmd), which names the SDK in these two variables.
cmake_path(SET KESTREL_DXC_FOLDER NORMALIZE "$ENV{WindowsSdkDir}/bin/$ENV{WindowsSDKVersion}/x64")
if(NOT EXISTS "${KESTREL_DXC_FOLDER}/dxcompiler.dll" OR NOT EXISTS "${KESTREL_DXC_FOLDER}/dxil.dll")
    message(FATAL_ERROR "dxcompiler.dll and dxil.dll, which Slang needs to write DXIL, are not in "
                        "${KESTREL_DXC_FOLDER}. Configure through tools/with-msvc.cmd, as the tasks do.")
endif()

# Dear ImGui has no build system; these are its source files, the two backends Kestrel uses and its
# FreeType loader. IMGUI_ENABLE_FREETYPE makes that loader the one Dear ImGui draws text with; it
# is PUBLIC because Dear ImGui's headers read it too, to choose the default loader.
add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_demo.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl3.cpp
    third_party/imgui/backends/imgui_impl_sdlgpu3.cpp
    third_party/imgui/misc/freetype/imgui_freetype.cpp
)
target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_FREETYPE)
# SYSTEM: Kestrel's warning options do not apply to these headers where first-party code includes them.
target_include_directories(imgui SYSTEM PUBLIC third_party/imgui third_party/imgui/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3 PRIVATE freetype)
