cmake_minimum_required(VERSION 3.28)
project(silly LANGUAGES C)
include(FetchContent)

set(BUILD_SHARED_LIBS OFF)
set(SDL_EXAMPLES OFF)
set(SDL_POWER OFF)
set(SDL_AUDIO OFF)
set(SDL_CAMERA OFF)
set(SDL_DIALOG OFF)
set(SDL_SENSOR OFF)
set(SDL_HIDAPI OFF)
set(SDL_HAPTIC OFF)
set(SDL_JOYSTICK OFF)
FetchContent_Declare(
  sdl
  GIT_REPOSITORY https://github.com/libsdl-org/SDL
  GIT_TAG        release-3.2.24
)

FetchContent_MakeAvailable(sdl)

option(SILLY_DEBUG "Turn on to produce debug build" ON)
add_executable(silly
    src/main.c
    src/common.c
    src/renderer.c
    src/sim.c
    src/experiments/physarum.c
    src/experiments/mandelbrot.c
    src/experiments/three_body.c
    src/experiments/maze.c
    )
target_link_libraries(silly PRIVATE SDL3-static)
target_compile_options(silly PRIVATE -Wall -Wextra -march=native)
if(SILLY_DEBUG)
    target_compile_options(silly PRIVATE -ggdb -Og)
    target_compile_definitions(silly PRIVATE SILLY_DEBUG)
else()
    target_compile_options(silly PRIVATE -O3)
endif()

target_compile_features(silly PRIVATE c_std_23)
target_include_directories(silly PRIVATE include)
