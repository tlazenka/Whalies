# raylib for an iPhone, an iPad, and a Mac with Catalyst, and its tests.
#
#   cmake -S Apps -B build/apps && cmake --build build/apps && ctest --test-dir build/apps
#
# In UIKit is what Xcode builds the apps with: Whaley.xcodeproj has them. Its part in plain C can be tested without a Mac. There a GPU that
# draws into memory takes the place of Metal, and a script that of UIKit: tests. A game is built on these with -DPLATFORM=UIKit:
#
#   cmake -S Ada -B build/ada-uikit -DPLATFORM=UIKit
#   HOST_VIEW=393x852@3 HOST_SCRIPT=Apps/tests/scripts/desks.txt HOST_SHOTS=/tmp build/ada-uikit/whaley-ada --mute

cmake_minimum_required(VERSION 3.20)
project(WhaleyApps VERSION 0.1.0 LANGUAGES C)

include(CTest)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

set(raylib_source "${CMAKE_CURRENT_SOURCE_DIR}/../Vendor/raylib/src")
foreach(part raudio rmodels rshapes rtext rtextures)
    list(APPEND raylib_parts "${raylib_source}/${part}.c")
endforeach()

# The games ask for a target of this name, and here it is this platform.
add_library(raylib STATIC ${raylib_parts} UIKit/rcore_uikit.c UIKit/gles.c tests/gpu_memory.c tests/host_script.c)
target_include_directories(raylib PUBLIC "${raylib_source}" UIKit PRIVATE tests)
target_compile_definitions(raylib PUBLIC PLATFORM_UIKIT GRAPHICS_API_OPENGL_ES2)
set_target_properties(raylib PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
find_package(Threads REQUIRED)
target_link_libraries(raylib PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(NOT MSVC)
    target_link_libraries(raylib PUBLIC m)
    set_source_files_properties(${raylib_parts} PROPERTIES COMPILE_OPTIONS "-w;-fno-strict-aliasing")
    set_source_files_properties(UIKit/gles.c tests/gpu_memory.c tests/host_script.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-pedantic")
endif()

if(BUILD_TESTING AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    foreach(test gles input)
        add_executable(${test}_test tests/${test}_test.c)
        target_link_libraries(${test}_test PRIVATE raylib)
        target_compile_options(${test}_test PRIVATE -Wall -Wextra)
        set_target_properties(${test}_test PROPERTIES C_STANDARD 99)
        add_test(NAME ${test} COMMAND ${test}_test "${raylib_source}/external/glad_gles2.h")
    endforeach()
    add_test(NAME frameworks COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/frameworks.cmake")
endif()
