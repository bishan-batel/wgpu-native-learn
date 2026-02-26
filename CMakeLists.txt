cmake_minimum_required(VERSION 3.16)

project(wgpu-native-learn LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set output directories to just lib and bin instead of keeping subdirectory structure
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Force colored outputs by default
option (FORCE_COLORED_OUTPUT "Always produce ANSI-colored output (GNU/Clang only)." TRUE)
if (${FORCE_COLORED_OUTPUT})
    if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
        add_compile_options (-fdiagnostics-color=always)
    elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        add_compile_options (-fcolor-diagnostics)
    endif ()
endif ()

option(USE_SCCACHE "Use sccache if available" ON)
option(CPM_USE_LOCAL_PACKAGES "Should CPM look for local packages?" ON)

if (${USE_SCCACHE})
  find_program(SCCACHE sccache)

  if (NOT EXISTS ${SCCACHE})
    message(WARNING "Failed to find SCCACHE, consider using to improve compilation times")
  else()
    message("Using SCCACHE ${SCCACHE}")
    set(CMAKE_C_COMPILER_LAUNCHER ${SCCACHE})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${SCCACHE})
  endif()

endif()

# Dependencies

include(cmake/CPM.cmake)

set(GLFW_BUILD_COCOA ON)
CPMAddPackage(
        NAME glfw3
        GITHUB_REPOSITORY "glfw/glfw"
        GIT_TAG "3.4"
        VERSION_MIN" 3.0.0"
)

add_subdirectory(./lib/WebGPU/)

CPMAddPackage(
        NAME glfw3webgpu
        GITHUB_REPOSITORY "eliemichel/glfw3webgpu"
        GIT_TAG "v1.3.0-alpha"
)

CPMAddPackage(
        NAME spdlog
        GITHUB_REPOSITORY "gabime/spdlog"
        GIT_TAG "v1.17.0"
        VERSION_MIN "1.16.0"
)

CPMAddPackage(
        NAME fmt
        GITHUB_REPOSITORY "fmtlib/fmt"
        GIT_TAG "12.1.0"
        VERSION_MIN "9.0.0"
)

CPMAddPackage(
    NAME cpptrace
    GITHUB_REPOSITORY "jeremy-rifkin/cpptrace"
    GIT_TAG "v1.0.4"
    VERSION_MIN" 1.0.0"
)

CPMAddPackage(
    NAME crab
    GITHUB_REPOSITORY "bishan-batel/crab"
    GIT_TAG 2.3.1
    VERSION_MIN 2.3.1
)

add_subdirectory(src)
