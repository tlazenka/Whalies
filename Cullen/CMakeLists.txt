# Countee Cullen's shelf: cullen-shelf, which searches it in a terminal, and its tests.
#
#   cmake -S Cullen -B build/cullen && cmake --build build/cullen && ctest --test-dir build/cullen
#
# POTSLOP/COUNTEE-CULLEN.md has the rest. Ada/CMakeLists.txt takes it from here, as his desk is in the same app
# as hers.

cmake_minimum_required(VERSION 3.20)
project(CullenShelf VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()
include(CTest)

# Gray Whale in C has found SQLite, and has the options of the compiler: WHALEY_WARNINGS_AS_ERRORS and WHALEY_SANITIZE.
if(NOT TARGET whaley_session)
    set(cullen_testing "${BUILD_TESTING}")
    set(BUILD_TESTING OFF)
    add_subdirectory(../C whaley EXCLUDE_FROM_ALL)
    set(BUILD_TESTING "${cullen_testing}")
    if(WHALEY_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()
if(NOT TARGET whaley_sqlite)
    message(FATAL_ERROR "The shelf needs SQLite 3.37 or later, and the compiler doesn't find it. macOS has it in the Command Line Tools: "
                        "xcode-select --install. Debian and Ubuntu call it libsqlite3-dev, and Fedora sqlite-devel.")
endif()
get_target_property(cullen_options whaley_session COMPILE_OPTIONS)

include(../Ada/embed.cmake)
file(STRINGS shelf.xcfilelist cullen_files REGEX "^[^#]")
list(TRANSFORM cullen_files REPLACE "^\\$\\(SRCROOT\\)" "${CMAKE_CURRENT_SOURCE_DIR}/..")
ada_embed(../Cullen/shelf.xcfilelist shelf_texts ${cullen_files})
ada_embed(../Cullen/proofs.txt proofs_txt)
ada_embed(../Cullen/evening.txt evening_txt)

add_library(cullen_shelf STATIC shelf.c proof.c texts.c ${ada_headers})
target_include_directories(cullen_shelf PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${ada_made}")
target_link_libraries(cullen_shelf PUBLIC whaley_sqlite)
target_compile_options(cullen_shelf PRIVATE ${cullen_options})

add_executable(cullen-shelf find.c)
target_link_libraries(cullen-shelf PRIVATE cullen_shelf)
target_compile_options(cullen-shelf PRIVATE ${cullen_options})

if(BUILD_TESTING)
    add_executable(cullen_shelf_test tests/shelf_test.c)
    target_link_libraries(cullen_shelf_test PRIVATE cullen_shelf)
    target_compile_options(cullen_shelf_test PRIVATE ${cullen_options})
    add_test(NAME shelf COMMAND cullen_shelf_test)
endif()
