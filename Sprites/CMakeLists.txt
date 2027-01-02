# The small language model that writes sprites: the library that reads it, the command sprites, and the tests.
#
#   cmake -S Sprites -B build/sprites && cmake --build build/sprites && ctest --test-dir build/sprites
#
# sprites.rom is the model. train.py makes it, and nothing here asks for that, or for a network. POTSLOP/SPRITES.md has the rest.

cmake_minimum_required(VERSION 3.20)
project(Sprites VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()
option(WHALEY_WARNINGS_AS_ERRORS "Warnings are errors" OFF)
option(WHALEY_SANITIZE "Build with the address and undefined-behaviour sanitizers" OFF)

add_compile_options(-Wall -Wextra $<$<BOOL:${WHALEY_WARNINGS_AS_ERRORS}>:-Werror>)
if(WHALEY_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

include(../Ada/embed.cmake)
ada_embed(../Sprites/sprites.rom sprites_rom)
add_library(sprites_model STATIC sprites.c)
target_include_directories(sprites_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(sprites main.c ${ada_headers})
target_include_directories(sprites PRIVATE "${ada_made}")
target_link_libraries(sprites PRIVATE sprites_model)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME sprites COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/test.py" "${CMAKE_CURRENT_SOURCE_DIR}/sprites.rom" $<TARGET_FILE:sprites>)
    endif()
endif()
