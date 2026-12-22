# Compiles and links one small program for each C++23 facility the first-party code relies on,
# with the first-party language and warning options, every time the project is configured. A facility is added here
# when code first uses it.
#
# One probe is expected to FAIL: discarding a [[nodiscard]] result must be a compile error,
# because the error-handling convention depends on that diagnostic. MSVC reports it as warning
# C4834 and, because warnings are errors, error C2220; the probe requires both, so that it cannot
# be satisfied by some other failure or by a warning that no longer stops the build.

function(kestrel_probe name expectation)
    try_compile(compiled
        SOURCES "${PROJECT_SOURCE_DIR}/cmake/probes/${name}.cpp"
        COMPILE_DEFINITIONS ${KESTREL_FIRST_PARTY_OPTIONS}
        OUTPUT_VARIABLE output
        NO_CACHE)

    if(expectation STREQUAL "compiles" AND NOT compiled)
        message(FATAL_ERROR "Toolchain check '${name}' did not compile:\n${output}")
    elseif(expectation STREQUAL "is_rejected" AND compiled)
        message(FATAL_ERROR "Toolchain check '${name}' compiled, but the compiler must reject it.")
    elseif(expectation STREQUAL "is_rejected" AND NOT (output MATCHES "C4834" AND output MATCHES "C2220"))
        message(FATAL_ERROR "Toolchain check '${name}' failed for an unexpected reason:\n${output}")
    endif()
    message(STATUS "Toolchain check: ${name} ${expectation}")
endfunction()

function(kestrel_check_toolchain_features)
    kestrel_probe(cxx23_mode compiles)
    kestrel_probe(std_expected compiles)
    kestrel_probe(std_span compiles)
    kestrel_probe(std_print compiles)
    kestrel_probe(std_log_facilities compiles)
    kestrel_probe(nodiscard_ignored is_rejected)
endfunction()
