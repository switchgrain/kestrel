# Compiler settings for code written in this repository. Vendored code never receives them.

# The language mode is given to the compiler directly. CMake 4.3 translates CXX_STANDARD 23 into
# /std:c++latest for MSVC, which also enables unfinished features of the next standard.
set(KESTREL_FIRST_PARTY_OPTIONS
    /std:c++23     # ISO C++23, the stable mode of MSVC 19.52
    /Zc:__cplusplus # __cplusplus reports 202302 and not the historical 199711
    /W4            # the highest generally useful warning level
    /WX            # warnings are errors
    /permissive-   # stricter standard conformance: most Microsoft language extensions are off
    /utf-8         # source files and string literals are UTF-8
    /Zc:preprocessor # the standard-conforming preprocessor
    /w14062        # a switch over an enum misses a value and has no default
    /w14242        # a conversion may lose data (narrowing)
    /w14254        # a bit-field conversion may lose data
    /w14265        # a class with virtual functions has a non-virtual destructor
)

# Marks `target` as first-party: it is compiled with the options above.
function(kestrel_first_party target)
    target_compile_options(${target} PRIVATE ${KESTREL_FIRST_PARTY_OPTIONS})
    if(KESTREL_SANITIZE_ADDRESS)
        target_compile_options(${target} PRIVATE /fsanitize=address)
        target_link_options(${target} PRIVATE /INCREMENTAL:NO)
    endif()
endfunction()
