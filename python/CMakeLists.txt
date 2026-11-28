# Python extension build for libprojectM, driven by scikit-build-core.
#
# This file lives in python/ and pulls the upstream libprojectM CMake project
# (one level up) into the same build, then compiles a pybind11 extension that
# statically links the resulting projectM library.

cmake_minimum_required(VERSION 3.21 FATAL_ERROR)
project(projectm_python LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# Upstream build options (set in the cache before adding the subproject).
# Keep the wheel slim: no SDL UI, playlist tool, tests, docs, or external deps.
# ---------------------------------------------------------------------------
set(ENABLE_SDL_UI OFF CACHE BOOL "" FORCE)
set(ENABLE_PLAYLIST OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(ENABLE_SYSTEM_GLM OFF CACHE BOOL "" FORCE)
set(ENABLE_SYSTEM_PROJECTM_EVAL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ENABLE_GLES OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(ENABLE_BOOST_FILESYSTEM OFF CACHE BOOL "" FORCE)

# Bring in the upstream libprojectM source tree.
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_BINARY_DIR}/upstream")

# ---------------------------------------------------------------------------
# pybind11 / Python extension
# ---------------------------------------------------------------------------
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(projectm_core
    projectm/_core.cpp
)

# Inside the projectm package the extension module is "_core".
set_target_properties(projectm_core PROPERTIES
    OUTPUT_NAME "_core"
)

# The static projectM target carries the C API include dirs and GL/filesystem
# libraries via its PUBLIC link interface.
target_link_libraries(projectm_core
    PRIVATE
        projectM
        libprojectM::API
)

# Install the extension into the projectm package inside the wheel.
install(TARGETS projectm_core
    LIBRARY DESTINATION projectm
)

# Ship the pure-Python modules alongside the extension.
install(DIRECTORY projectm/
    DESTINATION projectm
    FILES_MATCHING PATTERN "*.py"
)

# Bundle the upstream LGPL license with the wheel.
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE.txt"
    DESTINATION .
)
