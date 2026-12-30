# Ada Lovelace teaches SQL, on what happens in Whaley: whaley-ada, and its tests.
#
#   cmake -S Ada -B build/ada && cmake --build build/ada && ctest --test-dir build/ada
#
# In lovelace is Ada, as llm-adalove has her, and in whaley what she needs for this. POTSLOP/ADA.md has the rest.
# Countee Cullen has a desk in the same app, and what he teaches there is in ../Cullen: POTSLOP/COUNTEE-CULLEN.md.

cmake_minimum_required(VERSION 3.20)
project(WhaleyAda VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

# Gray Whale in C has the game, SQLite, whaley_log, and raylib, whose PLATFORM is Desktop for a window, or Memory for none. It has
# its options and tests, too: WHALEY_WARNINGS_AS_ERRORS and WHALEY_SANITIZE count here as well. The stadium has all of that already
# when it takes the desks from here: Whale-Clooney/Engine/CMakeLists.txt.
include(CTest)
if(NOT TARGET whaley_log)
    set(ada_testing "${BUILD_TESTING}")
    set(BUILD_TESTING OFF)
    set(WHALEY_FRONTEND ON)
    add_subdirectory(../C whaley EXCLUDE_FROM_ALL)
    set(BUILD_TESTING "${ada_testing}")
endif()
if(NOT TARGET whaley_log)
    message(FATAL_ERROR "Ada needs SQLite 3.37 or later, and the compiler doesn't find it. macOS has it in the Command Line Tools: "
                        "xcode-select --install. Debian and Ubuntu call it libsqlite3-dev, and Fedora sqlite-devel.")
endif()
get_target_property(ada_options whaley_log COMPILE_OPTIONS)
if(WHALEY_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---- Countee Cullen's shelf ----

add_subdirectory(../Cullen cullen)

# ---- Ada ----

include(embed.cmake)
ada_embed(whaley/notes.json notes_json)
ada_embed(../Cullen/notes.json cullen_notes_json)
ada_embed(../Cullen/cullen.schema.json cullen_schema)
ada_embed(../Cullen/copper.json copper_json)
ada_embed(../Cullen/visits.txt cullen_visits_txt)
ada_embed(../Cullen/mood-indigo.mid mood_indigo_mid)
ada_embed(../Cullen/countee-cullen.png countee_cullen_png)
ada_embed(lovelace/schemas/adalove.schema.json adalove_schema)
ada_embed(lovelace/schemas/event.schema.json event_schema)
ada_embed(lovelace/schemas/x-ui.schema.json x_ui_schema)
ada_embed(lovelace/assets/nocturne.mid nocturne_mid)
ada_embed(lovelace/assets/art/ada.png ada_png)
ada_embed(lovelace/assets/art/ada-lovelace.png ada_lovelace_png)
foreach(font text.otf bold.otf code.otf label.otf signs.otf brush.otf glyphic.ttf poster.ttf regency.ttf highway.ttf stadium.ttf plain.ttf plain-bold.ttf)
    string(REGEX REPLACE "[.-]" "_" name "${font}")
    ada_embed(lovelace/assets/fonts/${font} ${name})
endforeach()

ada_embed(lovelace/assets/fonts/xerox-star/xerox-star.otf star_otf)

# The paintings of the levels, from 1 to 6, and what the levels are built of
set(level 0)
foreach(painting dazzle_ships creation omnibus meninas scapegoat lacemaker)
    math(EXPR level "${level} + 1")
    ada_embed(../Assets/level${level}.png ${painting}_png)
endforeach()
foreach(piece whaleland-tileset whaleland-tileset2 whaleland-tileset3 whaleland-flame01 whaley-expressions coin)
    string(REPLACE "-" "_" name "${piece}")
    ada_embed(../Assets/${piece}.png ${name}_png)
endforeach()

file(GLOB ada_core CONFIGURE_DEPENDS lovelace/core/*.c)
file(GLOB ada_picture CONFIGURE_DEPENDS lovelace/frontend/raylib/*.c)
list(FILTER ada_picture EXCLUDE REGEX "/main\\.c$")
# The game in letters is what the terminal has: ../C/frontends/text.
add_library(ada STATIC ${ada_core} ${ada_picture} whaley/whaley_pictures.c whaley/whaley_moments.c whaley/whaley_tables.c
    ../C/frontends/text/letters.c ../C/frontends/text/screen.c ../Cullen/cullen.c ../Cullen/visits.c ${ada_headers})
target_include_directories(ada PUBLIC lovelace/core lovelace/frontend/raylib "${ada_made}" PRIVATE ../C/frontends/text)
set_source_files_properties(../C/frontends/text/screen.c PROPERTIES COMPILE_DEFINITIONS "_POSIX_C_SOURCE=200809L;_DEFAULT_SOURCE;_DARWIN_C_SOURCE")
target_link_libraries(ada PUBLIC whaley_log cullen_shelf whaley_painter raylib)
target_compile_options(ada PRIVATE ${ada_options})
target_compile_definitions(ada PRIVATE "ADA_GAME=<whaley_ada.h>")

add_executable(whaley-ada lovelace/frontend/raylib/main.c)
target_link_libraries(whaley-ada PRIVATE ada)
target_compile_options(whaley-ada PRIVATE ${ada_options})
target_compile_definitions(whaley-ada PRIVATE "ADA_GAME=<whaley_ada.h>")

# MIDI files as tables of SQLite: make try-music
add_executable(ada-music music.c)
target_link_libraries(ada-music PRIVATE ada)
target_compile_options(ada-music PRIVATE ${ada_options})

# ---- the tests ----

if(BUILD_TESTING)
    add_executable(ada_log_test tests/log_test.c)
    target_link_libraries(ada_log_test PRIVATE ada)
    target_compile_options(ada_log_test PRIVATE ${ada_options})
    add_test(NAME log COMMAND ada_log_test "${CMAKE_CURRENT_SOURCE_DIR}/../Recordings")

    add_executable(cullen_test ../Cullen/tests/cullen_test.c)
    target_link_libraries(cullen_test PRIVATE ada)
    target_compile_options(cullen_test PRIVATE ${ada_options})
    add_test(NAME cullen COMMAND cullen_test)

    add_executable(tunes_test tests/tunes_test.c)
    target_link_libraries(tunes_test PRIVATE ada)
    target_compile_options(tunes_test PRIVATE ${ada_options})
    add_test(NAME tunes COMMAND tunes_test "${CMAKE_CURRENT_SOURCE_DIR}/../POTSLOP/MUSIC.md")

    if(NOT WIN32)
        add_executable(room_test ../Cullen/tests/room_test.c)
        target_link_libraries(room_test PRIVATE ada)
        target_compile_options(room_test PRIVATE ${ada_options})
        add_test(NAME room COMMAND room_test)
    endif()

    # Asked from a terminal, it opens no window. This log is gone afterwards.
    add_test(NAME ask COMMAND whaley-ada --log none --ask "SELECT kind, count(*) AS n FROM moment(2, 0) GROUP BY kind")
    set_tests_properties(ask PROPERTIES PASS_REGULAR_EXPRESSION "^kind\tn\nbubble\t3\ncoin\t38\nflame\t99\nwhale\t1\n$")

    # Not a test by itself: make test-postgres has what it writes compared with what Postgres says.
    add_executable(cullen_pairs ../Cullen/tests/pairs.c)
    target_link_libraries(cullen_pairs PRIVATE ada)
    target_compile_options(cullen_pairs PRIVATE ${ada_options})

    # The players do the same as when whaley/players.sql was written.
    add_executable(ada_players tests/players.c)
    target_link_libraries(ada_players PRIVATE ada)
    target_compile_options(ada_players PRIVATE ${ada_options})
    add_test(NAME players COMMAND sh -c "\"$1\" | diff \"$2\" -" sh $<TARGET_FILE:ada_players> "${CMAKE_CURRENT_SOURCE_DIR}/whaley/players.sql")

    # Scripts play her in a window that is not there.
    if(PLATFORM STREQUAL "Memory")
        add_executable(ada_window_test tests/window_test.c)
        target_link_libraries(ada_window_test PRIVATE ada)
        target_compile_options(ada_window_test PRIVATE ${ada_options})
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shots")
        file(GLOB ada_scripts CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/scripts/*.txt")
        foreach(script IN LISTS ada_scripts)
            get_filename_component(name "${script}" NAME_WE)
            add_test(NAME window.${name} COMMAND ada_window_test "${script}" --shots "${CMAKE_CURRENT_BINARY_DIR}/shots")
        endforeach()

        # And the program itself, as Xcode starts it: that adds the last two.
        add_test(NAME program COMMAND whaley-ada --log "${CMAKE_CURRENT_BINARY_DIR}/program.sqlite" --mute --frames 5 -NSDocumentRevisionsDebugMode YES)
    endif()
endif()
