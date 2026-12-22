# The toolchain Kestrel V2 is built with. Configuring with anything else stops here, so that a
# different compiler or SDK is a deliberate change to this file and never an accident.
#
# tools/with-msvc.cmd selects the same toolset and SDK; change both together.

set(KESTREL_PINNED_MSVC_COMPILER "19.52") # cl.exe major.minor, from MSVC toolset 14.52
set(KESTREL_PINNED_WINDOWS_SDK "10.0.26100.0")

option(KESTREL_ALLOW_UNPINNED_TOOLCHAIN "Configure with a compiler or SDK other than the pinned one" OFF)

function(kestrel_check_toolchain_pin)
    set(problems "")

    # The pin is a major.minor pair, so compare those two parts and accept any patch release.
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" compiler_major_minor "${CMAKE_CXX_COMPILER_VERSION}")
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        list(APPEND problems "the compiler is ${CMAKE_CXX_COMPILER_ID}, not MSVC")
    elseif(NOT compiler_major_minor STREQUAL KESTREL_PINNED_MSVC_COMPILER)
        list(APPEND problems "cl.exe is ${CMAKE_CXX_COMPILER_VERSION}, not ${KESTREL_PINNED_MSVC_COMPILER}.x")
    endif()

    # MSVC names the processor it compiles for; a pointer size alone would also accept ARM64.
    if(NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
        list(APPEND problems "the target is ${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}, not x64")
    endif()

    # vcvars64.bat exports the SDK it selected, with a trailing backslash; with Ninja that
    # environment decides which SDK is used.
    string(REGEX REPLACE "[/\\]+$" "" windows_sdk "$ENV{WindowsSDKVersion}")
    if(NOT windows_sdk STREQUAL KESTREL_PINNED_WINDOWS_SDK)
        list(APPEND problems "the Windows SDK is '${windows_sdk}', not ${KESTREL_PINNED_WINDOWS_SDK}")
    endif()

    if(problems)
        list(JOIN problems "; " text)
        if(KESTREL_ALLOW_UNPINNED_TOOLCHAIN)
            message(WARNING "Unpinned toolchain: ${text}.")
        else()
            message(FATAL_ERROR
                "Unpinned toolchain: ${text}. Configure through tools/with-msvc.cmd, "
                "or pass -DKESTREL_ALLOW_UNPINNED_TOOLCHAIN=ON to try another one.")
        endif()
    endif()

    message(STATUS "Kestrel toolchain: MSVC ${CMAKE_CXX_COMPILER_VERSION} ${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}, Windows SDK ${windows_sdk}, "
        "CMake ${CMAKE_VERSION}, ${CMAKE_GENERATOR}")
endfunction()
