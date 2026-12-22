# Kestrel V2. The whole first-party build is in this file; the helpers it includes are in cmake/.
cmake_minimum_required(VERSION 3.30)

project(kestrel VERSION 0.0.0 LANGUAGES CXX)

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

# --- app: the executable.
add_executable(kestrel src/app/main.cpp)
target_link_libraries(kestrel PRIVATE kestrel_base)
target_compile_definitions(kestrel PRIVATE KESTREL_VERSION="${PROJECT_VERSION}")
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

# The executable starts and exits with success. The test has no output pattern on purpose: with
# one, CTest would stop looking at the exit code.
add_test(NAME app_smoke COMMAND kestrel)
