cmake_minimum_required(VERSION 3.25)
project(bully VERSION 0.2.0 LANGUAGES CXX)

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
option(BULLY_STATIC "Link static runtime where supported" OFF)
set(BULLY_ARCH "native" CACHE STRING "Target architecture (native, avx2, generic)")
set_property(CACHE BULLY_ARCH PROPERTY STRINGS "native" "avx2" "generic")

if(BULLY_STATIC AND (MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"))
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Strict warnings and optimization flags scoped only to Bully targets
add_library(bully_build_options INTERFACE)
if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    target_compile_definitions(bully_build_options INTERFACE NOMINMAX)
    target_compile_options(bully_build_options INTERFACE
        /W4 /WX /permissive- /utf-8 /EHsc
        $<$<CONFIG:Release>:/O2 /DNDEBUG>
        $<$<CONFIG:Debug>:/Od /Zi>
    )
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|ARM64" AND
       (BULLY_ARCH STREQUAL "native" OR BULLY_ARCH STREQUAL "avx2"))
        target_compile_options(bully_build_options INTERFACE /arch:AVX2)
    endif()
else()
    target_compile_options(bully_build_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        -Wsign-conversion -Wcast-align -Wunused -Woverloaded-virtual -Werror
        $<$<CONFIG:Release>:-O3 -DNDEBUG>
        $<$<CONFIG:Debug>:-O0 -g>
    )
    if(NOT (APPLE AND CMAKE_OSX_ARCHITECTURES MATCHES ";"))
        if(APPLE OR CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64|AARCH64")
            if(BULLY_ARCH STREQUAL "native")
                target_compile_options(bully_build_options INTERFACE $<$<CONFIG:Release>:-mcpu=native>)
            endif()
        elseif(BULLY_ARCH STREQUAL "native")
            target_compile_options(bully_build_options INTERFACE $<$<CONFIG:Release>:-march=native>)
        elseif(BULLY_ARCH STREQUAL "avx2")
            target_compile_options(bully_build_options INTERFACE $<$<CONFIG:Release>:-march=x86-64-v3>)
        elseif(BULLY_ARCH STREQUAL "generic")
            target_compile_options(bully_build_options INTERFACE $<$<CONFIG:Release>:-march=x86-64>)
        endif()
    endif()
    if(BULLY_STATIC AND NOT APPLE)
        target_link_options(bully_build_options INTERFACE -static)
    endif()
endif()

# Core engine library (shared between executable and unit tests)
add_library(bully_core STATIC
    src/bench.cpp
    src/bitboard.cpp
    src/eval.cpp
    src/movegen.cpp
    src/position.cpp
    src/search.cpp
    src/uci.cpp
)
target_include_directories(bully_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(bully_core PUBLIC BULLY_VERSION="${PROJECT_VERSION}")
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
        tests/test_bench.cpp
        tests/test_bitboard.cpp
        tests/test_eval.cpp
        tests/test_perft.cpp
        tests/test_position.cpp
        tests/test_search.cpp
        tests/test_uci.cpp
    )
    target_link_libraries(tests PRIVATE bully_core GTest::gtest_main)
    if(bully_ipo_supported)
        set_target_properties(tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    endif()

    include(GoogleTest)
    gtest_discover_tests(tests)
endif()
