# The C version of the game as a library for src/Inside.idr, which moves the whale in it: the test that replays the
# recordings, and with -DWHALEY_FRONTEND=ON -DPLATFORM=Desktop gray-whale-c-raylib as well, the game in a window.
#
#   cmake -S Idris/inside -B Idris/build/inside && cmake --build Idris/build/inside --target whaley_inside

cmake_minimum_required(VERSION 3.20)
project(WhaleyInside LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()
set(CMAKE_C_STANDARD 99)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_TESTING OFF CACHE BOOL "The engine's own tests" FORCE)
set(engine "${CMAKE_CURRENT_SOURCE_DIR}/../../C")
add_subdirectory("${engine}" engine)

# Idris looks for the library in the folder that IDRIS2_LIBS names.
add_library(whaley_inside SHARED inside.c "${engine}/tests/replay.c")
target_link_libraries(whaley_inside PRIVATE whaley_look)
target_compile_options(whaley_inside PRIVATE -Wall -Wextra -Wno-unused-parameter)
set_source_files_properties("${engine}/tests/replay.c" PROPERTIES COMPILE_DEFINITIONS "main=inside_check;whaley_create=inside_create")
if(WHALEY_FRONTEND)
    target_sources(whaley_inside PRIVATE "${engine}/frontends/raylib/main.c")
    target_link_libraries(whaley_inside PRIVATE raylib)
    target_compile_definitions(whaley_inside PRIVATE INSIDE_PLAY)
    set_source_files_properties("${engine}/frontends/raylib/main.c" PROPERTIES COMPILE_DEFINITIONS "main=inside_play;whaley_create=inside_create")
endif()
