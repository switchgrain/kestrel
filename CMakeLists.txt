# Kestrel V2. The whole first-party build is in this file; the helpers it includes are in cmake/.
cmake_minimum_required(VERSION 3.30)

# C is for SDL3, which is built from source; Kestrel itself is C++.
project(kestrel VERSION 0.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no C++ modules, so no dependency-scanning step per file
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # build/<preset>/compile_commands.json, read by clang-tidy

option(KESTREL_SANITIZE_ADDRESS "Build first-party code with AddressSanitizer" OFF)
if(KESTREL_SANITIZE_ADDRESS)
    # MSVC's run-time checks (/RTC1, a Debug default) cannot be combined with AddressSanitizer.
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(toolchain_pin)
include(first_party)
include(toolchain_checks)

kestrel_check_toolchain_pin()
kestrel_check_toolchain_features()

# Every program and DLL goes to the top of the build folder, so that kestrel.exe finds SDL3.dll
# beside it.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
include(dependencies)

# --- base: types, errors, checked arithmetic and the log. Depends on the standard library only.
add_library(kestrel_base STATIC
    src/base/checked_math.cpp
    src/base/checked_math.hpp
    src/base/defer.hpp
    src/base/log.cpp
    src/base/log.hpp
    src/base/result.hpp
    src/base/types.hpp
)
target_include_directories(kestrel_base PUBLIC src) # first-party includes read "base/types.hpp"
kestrel_first_party(kestrel_base)

# --- platform: what Kestrel asks of the operating system, through SDL3.
add_library(kestrel_platform STATIC
    src/platform/places.cpp
    src/platform/frame.hpp
    src/platform/frame_windows.cpp
    src/platform/places.hpp
)
# The two definitions trim windows.h: no rarely used parts, and no min and max macros, which
# break std::min and std::max. comctl32 has SetWindowSubclass, which frame_windows.cpp uses.
target_compile_definitions(kestrel_platform PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kestrel_platform PUBLIC kestrel_base PRIVATE SDL3::SDL3 comctl32)
kestrel_first_party(kestrel_platform)

# The fonts in assets/fonts, written as C++ data by tools/fonts/generate.py whenever a font or the
# script changes. The result is build output, not committed: nobody reads 900 KB of numbers.
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
set(font_files_folder "${CMAKE_BINARY_DIR}/generated/fonts")
# The script names the files it reads. Each is a dependency whether or not it exists, so that a
# font that goes missing stops the build instead of leaving the last copy built in.
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/fonts/generate.py" --list
    OUTPUT_VARIABLE font_files OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY
)
add_custom_command(
    OUTPUT "${font_files_folder}/font_files.cpp" "${font_files_folder}/font_files.hpp"
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/fonts/generate.py" "${font_files_folder}"
    DEPENDS "${PROJECT_SOURCE_DIR}/tools/fonts/generate.py" ${font_files}
    COMMENT "Writing the fonts as C++ data"
    VERBATIM
)

# The icons in assets/design/icons, written as lines in C++ by tools/icons/generate.py. Unlike the
# fonts, the icons are whatever files are in the folder, so the list of them is written to a file
# that the generated data depends on: adding or removing an icon then rebuilds it.
set(icon_data_folder "${CMAKE_BINARY_DIR}/generated/icons")
file(GLOB icon_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/design/icons/*.svg")
list(APPEND icon_files "${PROJECT_SOURCE_DIR}/assets/design/logo/kestrel-icon.svg")
file(GENERATE OUTPUT "${icon_data_folder}/icon_list.txt" CONTENT "${icon_files}")
add_custom_command(
    OUTPUT "${icon_data_folder}/icon_data.cpp" "${icon_data_folder}/icon_data.hpp"
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/icons/generate.py" "${icon_data_folder}"
    DEPENDS "${PROJECT_SOURCE_DIR}/tools/icons/generate.py" "${icon_data_folder}/icon_list.txt" ${icon_files}
    COMMENT "Writing the icons as C++ data"
    VERBATIM
)

# --- ui: the design system as Dear ImGui sees it. tokens.hpp is generated from
# assets/design/tokens.json by `task tokens` and committed.
add_library(kestrel_ui STATIC
    "${font_files_folder}/font_files.cpp"
    "${icon_data_folder}/icon_data.cpp"
    src/ui/fonts.cpp
    src/ui/fonts.hpp
    src/ui/icons.cpp
    src/ui/buttons.cpp
    src/ui/buttons.hpp
    src/ui/icons.hpp
    src/ui/logo.cpp
    src/ui/logo.hpp
    src/ui/theme.cpp
    src/ui/theme.hpp
    src/ui/tokens.hpp
)
# The fonts' data is used inside ui only. The icons' header names every icon, so whatever uses
# ui needs it too.
target_include_directories(kestrel_ui PRIVATE "${font_files_folder}" PUBLIC "${icon_data_folder}")
target_link_libraries(kestrel_ui PUBLIC kestrel_base imgui)
kestrel_first_party(kestrel_ui)

# Kestrel's shaders, compiled for Vulkan and Direct3D 12 and written as C++ data by
# tools/shaders/generate.py. For now there is one, the fixture.
set(shader_data_folder "${CMAKE_BINARY_DIR}/generated/shaders")
add_custom_command(
    OUTPUT "${shader_data_folder}/shader_data.cpp" "${shader_data_folder}/shader_data.hpp"
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/shaders/generate.py" "${KESTREL_SLANGC}"
            "${KESTREL_DXC_FOLDER}" "${shader_data_folder}" "${PROJECT_SOURCE_DIR}/src/app/shader_fixture.slang"
    DEPENDS "${PROJECT_SOURCE_DIR}/tools/shaders/generate.py" "${PROJECT_SOURCE_DIR}/src/app/shader_fixture.slang"
    COMMENT "Compiling the shaders and writing them as C++ data"
    VERBATIM
)

# --- app: start-up and the event loop, as a library so that tests can call into it, and the
# executable, which is only main.
add_library(kestrel_app STATIC
    src/app/arguments.cpp
    src/app/arguments.hpp
    src/app/frame.cpp
    src/app/frame.hpp
    src/app/interface.cpp
    src/app/interface.hpp
    src/app/run.cpp
    src/app/run.hpp
    src/app/settings.cpp
    src/app/settings.hpp
    src/app/shader_fixture.cpp
    src/app/shader_fixture.hpp
    src/app/shader_fixture.slang
    src/app/title_bar.cpp
    src/app/title_bar.hpp
    "${shader_data_folder}/shader_data.cpp"
    "${shader_data_folder}/shader_data.hpp"
)
target_include_directories(kestrel_app PRIVATE "${shader_data_folder}")
target_link_libraries(kestrel_app PUBLIC kestrel_base kestrel_ui PRIVATE kestrel_platform imgui SDL3::SDL3)
target_compile_definitions(kestrel_app PRIVATE KESTREL_VERSION="${PROJECT_VERSION}")
kestrel_first_party(kestrel_app)

# The manifest makes the process's code page UTF-8; main relies on it for its arguments.
add_executable(kestrel src/app/main.cpp src/app/kestrel.manifest)
target_link_libraries(kestrel PRIVATE kestrel_app)
kestrel_first_party(kestrel)

# --- tests: one executable per module, run by CTest.
enable_testing()

add_executable(kestrel_base_tests
    tests/base/base_tests.cpp
    tests/base/base_tests.hpp
    tests/base/checked_math_test.cpp
    tests/base/defer_test.cpp
    tests/base/log_test.cpp
    tests/support/check.hpp
)
target_include_directories(kestrel_base_tests PRIVATE tests)
target_link_libraries(kestrel_base_tests PRIVATE kestrel_base)
kestrel_first_party(kestrel_base_tests)
add_test(NAME base COMMAND kestrel_base_tests)

add_executable(kestrel_app_tests
    tests/app/app_tests.cpp
    tests/app/app_tests.hpp
    tests/app/arguments_test.cpp
    tests/app/settings_test.cpp
    tests/app/title_bar_test.cpp
    tests/support/check.hpp
)
target_include_directories(kestrel_app_tests PRIVATE tests)
target_link_libraries(kestrel_app_tests PRIVATE kestrel_app SDL3::SDL3)
kestrel_first_party(kestrel_app_tests)
add_test(NAME app COMMAND kestrel_app_tests)

add_executable(kestrel_ui_tests
    tests/ui/fonts_test.cpp
    tests/ui/icons_test.cpp
    tests/ui/theme_test.cpp
    tests/ui/ui_tests.cpp
    tests/ui/ui_tests.hpp
    tests/support/check.hpp
)
target_include_directories(kestrel_ui_tests PRIVATE tests)
target_link_libraries(kestrel_ui_tests PRIVATE kestrel_ui)
kestrel_first_party(kestrel_ui_tests)
add_test(NAME ui COMMAND kestrel_ui_tests)

# The generators' own tests, and that the committed token header is what its generator writes today.
add_test(NAME icons_generator
    COMMAND Python3::Interpreter -m unittest discover -s "${PROJECT_SOURCE_DIR}/tools/icons" -p "*_test.py")
add_test(NAME shaders_generator
    COMMAND Python3::Interpreter -m unittest discover -s "${PROJECT_SOURCE_DIR}/tools/shaders" -p "*_test.py")
add_test(NAME fonts_generator
    COMMAND Python3::Interpreter -m unittest discover -s "${PROJECT_SOURCE_DIR}/tools/fonts" -p "*_test.py")
add_test(NAME tokens_generator
    COMMAND Python3::Interpreter -m unittest discover -s "${PROJECT_SOURCE_DIR}/tools/tokens" -p "*_test.py")
add_test(NAME tokens_are_up_to_date
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/tokens/generate.py" --check)

# The tests below run the executable through cmake/run_and_expect.cmake, which checks the
# exact exit code and what the run wrote. They have a short time limit, so that a Kestrel that
# never leaves its event loop fails the test instead of holding it for CTest's default of 25
# minutes. Each has a settings folder of its own, so that a test never writes to the user's.
set(run_and_expect "${PROJECT_SOURCE_DIR}/cmake/run_and_expect.cmake")

# Kestrel opens a real window, starts the GPU, runs its default layout builder, draws, runs three
# turns of its event loop and exits with 0; its log says so. It does not show where the panes
# ended up, what the picture looks like, or that the window became visible. It needs a desktop session: the video driver is named,
# so that SDL cannot fall back on one that draws nothing. The folder's name has a character
# outside ASCII, to show that such a path survives the command line.
set(window_settings "${CMAKE_BINARY_DIR}/test-settings-井")
add_test(NAME app_window
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=0 "-DEXPECT_FILE=${window_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Built the default layout with 9 panes" "-DEXPECT_TEXT_2= Drew a frame"
            "-DEXPECT_TEXT_3= Left the event loop after 3 turns" "-DREMOVE_FIRST=${window_settings}"
            -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --frames 3 --log-level debug --settings-folder "${window_settings}")
set_tests_properties(app_window PROPERTIES LABELS "window" ENVIRONMENT "SDL_VIDEO_DRIVER=windows")

# An argument Kestrel does not know is refused with exit code 2 before anything is opened: the
# settings folder given before it is never created.
set(refused_settings "${CMAKE_BINARY_DIR}/test-settings-refused")
add_test(NAME app_refuses_an_unknown_argument
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=2 "-DEXPECT_NO_FILE=${refused_settings}" -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --settings-folder "${refused_settings}" --no-such-argument)

# Without video, and with video but without a GPU, Kestrel says why and exits with 1. A driver
# name that does not exist stands for a machine that has none.
set(no_video_settings "${CMAKE_BINARY_DIR}/test-settings-no-video")
add_test(NAME app_stops_without_video
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=1 "-DEXPECT_FILE=${no_video_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Could not start video: " -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --frames 3 --settings-folder "${no_video_settings}")
set_tests_properties(app_stops_without_video PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-such-driver")

set(no_gpu_settings "${CMAKE_BINARY_DIR}/test-settings-no-gpu")
add_test(NAME app_stops_without_a_gpu
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=1 "-DEXPECT_FILE=${no_gpu_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Could not start the GPU: " -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --frames 3 --settings-folder "${no_gpu_settings}")
set_tests_properties(app_stops_without_a_gpu PROPERTIES LABELS "window" ENVIRONMENT "SDL_GPU_DRIVER=no-such-driver")

# With --headless Kestrel starts as far as its log and exits with 0, having opened no window
# and started no GPU. The video driver that does not exist would stop it if it tried.
set(headless_settings "${CMAKE_BINARY_DIR}/test-settings-headless")
add_test(NAME app_headless
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=0 "-DEXPECT_FILE=${headless_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Running headless" "-DEXPECT_NO_TEXT= Opened the window" -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --headless --settings-folder "${headless_settings}")
set_tests_properties(app_headless PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-such-driver")

# What one run leaves, the next one uses. The first run starts with no settings, builds the
# default layout and is told to use the light theme. The second is told no theme: it must use
# the light one and the layout it reads, and so build no layout of its own.
set(remembered_settings "${CMAKE_BINARY_DIR}/test-settings-remembered")
add_test(NAME app_leaves_settings
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=0 "-DEXPECT_FILE=${remembered_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Built the default layout with 9 panes" "-DREMOVE_FIRST=${remembered_settings}"
            -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --frames 3 --theme light --settings-folder "${remembered_settings}")
add_test(NAME app_uses_what_the_last_run_left
    COMMAND "${CMAKE_COMMAND}" -DEXPECT_EXIT=0 "-DEXPECT_FILE=${remembered_settings}/kestrel.log"
            "-DEXPECT_TEXT_1= Read the layout of the last run" "-DEXPECT_TEXT_2= Using the light theme"
            "-DEXPECT_NO_TEXT= Built the default layout" -P "${run_and_expect}"
            -- $<TARGET_FILE:kestrel> --frames 3 --settings-folder "${remembered_settings}")
set_tests_properties(app_leaves_settings PROPERTIES FIXTURES_SETUP remembered_settings)
set_tests_properties(app_uses_what_the_last_run_left PROPERTIES FIXTURES_REQUIRED remembered_settings)
set_tests_properties(app_leaves_settings app_uses_what_the_last_run_left
    PROPERTIES LABELS "window" ENVIRONMENT "SDL_VIDEO_DRIVER=windows")

set_tests_properties(app_window app_refuses_an_unknown_argument app_stops_without_video app_stops_without_a_gpu
                     app_headless app_leaves_settings app_uses_what_the_last_run_left
    PROPERTIES TIMEOUT 30)
