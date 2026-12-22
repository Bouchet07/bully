cmake_minimum_required(VERSION 3.25)
project(bully VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Automatically activate repository Git hooks inside a Git worktree
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" config core.hooksPath .githooks
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_QUIET ERROR_QUIET
    )
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type (Release, Debug)" FORCE)
endif()

option(BULLY_BUILD_TESTS "Build unit tests" ON)

# Strict warnings and optimization flags scoped only to Bully targets
add_library(bully_build_options INTERFACE)
if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    target_compile_definitions(bully_build_options INTERFACE NOMINMAX)
    target_compile_options(bully_build_options INTERFACE
        /W4 /WX /permissive- /utf-8 /EHsc
        $<$<CONFIG:Release>:/O2 /DNDEBUG>
        $<$<CONFIG:Debug>:/Od /Zi>
    )
else()
    target_compile_options(bully_build_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        -Wsign-conversion -Wcast-align -Wunused -Woverloaded-virtual -Werror
        $<$<CONFIG:Release>:-O3 -march=native -DNDEBUG>
        $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Core engine library (shared between executable and unit tests)
add_library(bully_core STATIC
    src/bitboard.cpp
    src/movegen.cpp
    src/position.cpp
    src/uci.cpp
)
target_include_directories(bully_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(bully_core PUBLIC bully_build_options)

add_executable(bully src/main.cpp)
target_link_libraries(bully PRIVATE bully_core)

# Link-Time Optimization (LTO) for Release builds
include(CheckIPOSupported)
check_ipo_supported(RESULT bully_ipo_supported)
if(bully_ipo_supported)
    set_target_properties(bully_core bully PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

# Unit tests (GoogleTest)
if(BULLY_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_executable(tests
        tests/test_bitboard.cpp
        tests/test_perft.cpp
        tests/test_position.cpp
        tests/test_uci.cpp
    )
    target_link_libraries(tests PRIVATE bully_core GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(tests)
endif()
