# Runs a program for a test and checks more than CTest does by itself.
#
#   cmake -DEXPECT_EXIT=<code>          the exact exit code; CTest alone only tells zero from non-zero
#         [-DEXPECT_FILE=<path>]        a file the run must write
#         [-DEXPECT_TEXT_1=<text>]      text that file must contain; also _2 and _3
#         [-DEXPECT_NO_TEXT=<text>]     text that file must not contain
#         [-DREMOVE_FIRST=<path>]       a file or folder to remove before the run
#         [-DEXPECT_NO_FILE=<path>]     a file or folder the run must not create
#         -P run_and_expect.cmake -- <program> [arguments...]
#
# The arguments are passed on through a CMake list, so none may be empty or contain a semicolon.

# Everything after "--" is the command.
set(command "")
set(after_separator FALSE)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(index RANGE ${last})
    if(after_separator)
        list(APPEND command "${CMAKE_ARGV${index}}")
    elseif("${CMAKE_ARGV${index}}" STREQUAL "--")
        set(after_separator TRUE)
    endif()
endforeach()

# What an earlier run left must not satisfy, or fail, this one.
foreach(path IN ITEMS "${REMOVE_FIRST}" "${EXPECT_FILE}" "${EXPECT_NO_FILE}")
    if(NOT path STREQUAL "")
        file(REMOVE_RECURSE "${path}")
        if(EXISTS "${path}")
            message(FATAL_ERROR "Could not remove ${path} before the run")
        endif()
    endif()
endforeach()

execute_process(COMMAND ${command} RESULT_VARIABLE exit_code)

if(NOT "${exit_code}" STREQUAL "${EXPECT_EXIT}")
    message(FATAL_ERROR "Expected exit code ${EXPECT_EXIT}, got ${exit_code}")
endif()

if(DEFINED EXPECT_FILE)
    if(NOT EXISTS "${EXPECT_FILE}" OR IS_DIRECTORY "${EXPECT_FILE}")
        message(FATAL_ERROR "The run did not write the file ${EXPECT_FILE}")
    endif()
    file(READ "${EXPECT_FILE}" content)
    foreach(number RANGE 1 3)
        if(DEFINED EXPECT_TEXT_${number})
            string(FIND "${content}" "${EXPECT_TEXT_${number}}" position)
            if(position EQUAL -1)
                message(FATAL_ERROR "${EXPECT_FILE} does not contain: ${EXPECT_TEXT_${number}}\n${content}")
            endif()
        endif()
    endforeach()
    if(DEFINED EXPECT_NO_TEXT)
        string(FIND "${content}" "${EXPECT_NO_TEXT}" position)
        if(NOT position EQUAL -1)
            message(FATAL_ERROR "${EXPECT_FILE} contains: ${EXPECT_NO_TEXT}\n${content}")
        endif()
    endif()
endif()

if(DEFINED EXPECT_NO_FILE AND EXISTS "${EXPECT_NO_FILE}")
    message(FATAL_ERROR "The run created ${EXPECT_NO_FILE}")
endif()
