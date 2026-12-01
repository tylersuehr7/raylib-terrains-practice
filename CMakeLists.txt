cmake_minimum_required(VERSION 3.25)
project(terrains VERSION 19.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------------------
# Warnings for first-party code. Fetched targets do not use it.
# ---------------------------------------------------------------------------
set(COMMON_WARNINGS
    -Wall -Wextra -Wpedantic -Wshadow -Wcast-align -Wunused -Wnull-dereference
    -Werror=return-type -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual
    -Wno-missing-field-initializers -Werror)
add_library(terrains_warnings INTERFACE)

# ---------------------------------------------------------------------------
# Third-party raylib library.
# ---------------------------------------------------------------------------
include(cmake/raylib.cmake)

# ---------------------------------------------------------------------------
# First-party libraries.
# ---------------------------------------------------------------------------
set(LIBRARY_PATH ${CMAKE_SOURCE_DIR}/lib)

add_library(terrains_core STATIC
    ${LIBRARY_PATH}/core/fly_camera.cpp
    ${LIBRARY_PATH}/core/application.cpp)
target_link_libraries(terrains_core PRIVATE terrains_raylib terrains_warnings)
target_include_directories(terrains_core PUBLIC ${LIBRARY_PATH})

add_library(terrains_terrain STATIC
    ${LIBRARY_PATH}/terrain/generators.cpp
    ${LIBRARY_PATH}/terrain/heightmap.cpp
    ${LIBRARY_PATH}/terrain/lighting.cpp
    ${LIBRARY_PATH}/terrain/low_poly_style.cpp
    ${LIBRARY_PATH}/terrain/noise.cpp
    ${LIBRARY_PATH}/terrain/terrain_mesh.cpp
    ${LIBRARY_PATH}/terrain/textured_style.cpp)
target_link_libraries(terrains_terrain PRIVATE terrains_raylib terrains_warnings)
target_include_directories(terrains_terrain PUBLIC ${LIBRARY_PATH})

add_executable(terrains ${LIBRARY_PATH}/main.cpp)
target_link_libraries(terrains PRIVATE terrains_warnings terrains_raylib terrains_core terrains_terrain)
