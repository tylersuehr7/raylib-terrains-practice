set(RAYLIB_VERSION 6.2)
set(RAYLIB_COMMIT 02566453880e06bec97f5b8160fa6fe1e98397ca)  # the tag 6.2 of github.com/raysan5/raylib

include(FetchContent)
FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG ${OU812_RAYLIB_COMMIT}
  GIT_SHALLOW FALSE
  SYSTEM
  ${OU812_RAYLIB_SUBDIR})
FetchContent_MakeAvailable(raylib)

add_library(terrains_raylib INTERFACE)
target_link_libraries(terrains_raylib INTERFACE raylib)

if(APPLE)
  target_link_libraries(terrains_raylib INTERFACE
      "-framework Cocoa"
      "-framework IOKit"
      "-framework CoreVideo"
      "-framework OpenGL")
endif()
