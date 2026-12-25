# Gray Whale on ObjFW with raylib for the window, the painting and the sound: the game and the cocos2d of the folder above,
# on the raylib that the Stadium vendors.
#
#     cmake -S ObjFW/raylib -B build/objfw-raylib && cmake --build build/objfw-raylib
#
# or `make raylib` in ObjFW. This needs clang and ObjFW 1.5, whose objfw-config has to be on the PATH or be given as
# -DOBJFW_CONFIG=. gray-whale-objfw-raylib is the game, film-raylib takes pictures of recorded games, and hello-raylib is what
# a program needs at least. With -DPLATFORM=Memory there is only the second, which then paints with raylib's software renderer
# and needs no display.

cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_OBJC_COMPILER AND NOT DEFINED ENV{OBJC})
    set(CMAKE_OBJC_COMPILER clang)      # gcc doesn't know ObjFW's runtime
endif()
project(WhaleyObjFWRaylib LANGUAGES C OBJC)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()
set(PLATFORM Desktop CACHE STRING "raylib platform: Desktop or Memory")

# A name is looked up, a path is taken as it is.
set(OBJFW_CONFIG objfw-config CACHE STRING "ObjFW's objfw-config, its name or its path")
unset(objfw_config CACHE)
find_program(objfw_config "${OBJFW_CONFIG}")
if(NOT objfw_config)
    message(FATAL_ERROR "This needs ObjFW 1.5, and there is no ${OBJFW_CONFIG}, which comes with it.\n"
        "  brew install objfw        installs it on macOS, and on Linux with Homebrew\n"
        "  https://objfw.nil.im      has its source\n"
        "If it is in an unusual place, say where: make raylib OBJFW_CONFIG=/path/to/objfw-config\n")
endif()
function(objfw_flags out)
    execute_process(COMMAND "${objfw_config}" ${ARGN} OUTPUT_VARIABLE flags COMMAND_ERROR_IS_FATAL ANY)
    string(STRIP "${flags}" flags)
    set(${out} "${flags}" PARENT_SCOPE)
endfunction()
objfw_flags(objfw_compile --cppflags --objcflags)
objfw_flags(objfw_link --ldflags --libs --rpath)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../Whale-Clooney/Engine/cmake/raylib.cmake")
stadium_raylib(ON)

# The game. The Makefile beside this folder has the reasons for the flags.
set(port "${CMAKE_CURRENT_SOURCE_DIR}/..")
file(GLOB port_sources CONFIGURE_DEPENDS "${port}/cocos2d/*.m" "${port}/cocos2d/Support/*.[mc]" "${port}/Support/*.m"
     "${port}/Game/*.m")
add_library(whaley_objfw STATIC ${port_sources})
target_include_directories(whaley_objfw PUBLIC "${port}/cocos2d" "${port}/Game" "${port}/Support" "${port}/Desktop")
target_compile_options(whaley_objfw PUBLIC -std=gnu11 -ffp-contract=off -Wall -Wextra -Wno-unused-parameter
                       "$<$<COMPILE_LANGUAGE:OBJC>:SHELL:${objfw_compile}>")
target_compile_definitions(whaley_objfw PUBLIC NDEBUG)
target_link_libraries(whaley_objfw PUBLIC "${objfw_link}")

add_executable(film-raylib "${port}/tests/Film.m" "${port}/tests/FilmRaylib.m" "${port}/tests/Recording.m"
               "${port}/tests/SimpleAudioEngine.m" CCRaylibPainter.m)
target_include_directories(film-raylib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(film-raylib PRIVATE whaley_objfw raylib)

if(NOT PLATFORM STREQUAL "Memory")
    add_executable(gray-whale-objfw-raylib "${port}/Desktop/DesktopApp.m" RaylibApp.m CCRaylibPainter.m SimpleAudioEngine.m)
    target_link_libraries(gray-whale-objfw-raylib PRIVATE whaley_objfw raylib)

    add_executable(hello-raylib HelloWorld.m CCRaylibPainter.m)
    target_link_libraries(hello-raylib PRIVATE whaley_objfw raylib)
endif()
