# C++23 for our own targets only. Third-party code keeps the project's C++20 default (top-level
# CMakeLists.txt): Catch2 must not fall back to a compiler's own default, which is C++14 on Visual
# Studio, or the tests could not link against it.
function(wolfen_set_language_standard target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)
endfunction()
