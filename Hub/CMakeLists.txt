# The hub's tool: hub, and its tests.
#
#   cmake -S Hub -B build/hub && cmake --build build/hub && ctest --test-dir build/hub
#
# POTSLOP/SLOP.MD has the rules that it holds the games to.

cmake_minimum_required(VERSION 3.20)
project(WhaleyHub VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()
include(CTest)

# Gray Whale in C has found SQLite, and has the options of the compiler: WHALEY_WARNINGS_AS_ERRORS and WHALEY_SANITIZE.
set(hub_testing "${BUILD_TESTING}")
set(BUILD_TESTING OFF)
add_subdirectory(../C whaley EXCLUDE_FROM_ALL)
set(BUILD_TESTING "${hub_testing}")
if(WHALEY_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
if(NOT TARGET whaley_sqlite)
    message(FATAL_ERROR "The logs need SQLite 3.37 or later, and the compiler doesn't find it. macOS has it in the Command Line Tools: "
                        "xcode-select --install. Debian and Ubuntu call it libsqlite3-dev, and Fedora sqlite-devel.")
endif()
get_target_property(hub_options whaley_session COMPILE_OPTIONS)

add_library(tomlc17 STATIC ../Vendor/tomlc17/src/tomlc17.c)
target_include_directories(tomlc17 PUBLIC ../Vendor/tomlc17/src)

add_executable(hub hub.c sha256.c)
target_link_libraries(hub PRIVATE tomlc17 whaley_sqlite)
target_compile_options(hub PRIVATE ${hub_options})

if(BUILD_TESTING)
    add_test(NAME rules COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/rules.sh" "$<TARGET_FILE:hub>")
endif()
