cmake_minimum_required(VERSION 3.25)
project(nexus VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Debug must say -O0 out loud: nix's clang wrapper adds -O2 (fortify hardening)
# to any command without an -O flag, and CMake's Debug only passes -g.
string(APPEND CMAKE_CXX_FLAGS_DEBUG " -O0")

# Warnings live on an INTERFACE target each of our targets links, so the flag
# list is in one place. -Werror keeps the clean state clean; if one warning
# must be tolerated for a while, add a commented -Wno-<name> instead of
# dropping -Werror.
add_library(nexus-warnings INTERFACE)
# -Wimplicit-fallthrough is not in -Wall/-Wextra for clang; a switch case
# without break/return is almost always a bug in a lexer or parser. Mark an
# intended one with [[fallthrough]];.
target_compile_options(nexus-warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wimplicit-fallthrough -Werror
)

add_subdirectory(src)

option(BUILD_TESTS "Build and register the nexus tests" ON)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
