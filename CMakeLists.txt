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

add_executable(terrains src/main.cpp)
target_link_libraries(terrains PRIVATE terrains_warnings terrains_raylib)
