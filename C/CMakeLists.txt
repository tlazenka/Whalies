# Gray Whale in C: the game of 2010 (core), the look it has today (presentation), the programs that show it in a window and in
# a terminal (frontends), and the test that replays every recorded frame of the original Objective-C game through the core.
#
#   cmake -S C -B build/c && cmake --build build/c && ctest --test-dir build/c
#
# The original itself is run by Objective-C/Harness, which has a Makefile of its own.

cmake_minimum_required(VERSION 3.20)
project(WhaleyEngine VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

# What all versions of the game share, and raylib, which is with Ms Gray Whale-Clooney
set(whaley_assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets")
set(whaley_recordings "${CMAKE_CURRENT_SOURCE_DIR}/../Recordings")
set(whaley_clooney "${CMAKE_CURRENT_SOURCE_DIR}/../Whale-Clooney/Engine")

option(WHALEY_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(WHALEY_SANITIZE "Build with the address and undefined-behaviour sanitizers" OFF)
option(WHALEY_FRONTEND "Build raylib and gray-whale-c-raylib (PLATFORM: Memory, Desktop or Web)" OFF)

# One IEEE operation at a time, as the original was compiled: a fused multiply-add rounds differently, and the traces
# hold the core to the last bit.
if(MSVC)
    set(whaley_options /W3 /fp:strict)
    if(WHALEY_WARNINGS_AS_ERRORS)
        list(APPEND whaley_options /WX)
    endif()
else()
    set(whaley_options -Wall -Wextra -Wno-unused-parameter -ffp-contract=off -fno-fast-math)
    if(WHALEY_WARNINGS_AS_ERRORS)
        list(APPEND whaley_options -Werror)
    endif()
    if(WHALEY_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

add_library(whaley_core STATIC
    core/whaley.c
    core/wy_data.c
    core/wy_dump.c
    core/wy_engine.c
    core/wy_game.c
    core/wy_hud.c
    core/wy_memory.c
    core/wy_menu.c
    core/wy_particles.c
    core/wy_render.c
    core/wy_save.c
    core/wy_state.c
    core/wy_trig.c)
target_include_directories(whaley_core PUBLIC core)
target_compile_options(whaley_core PRIVATE ${whaley_options})

add_library(whaley_look STATIC presentation/whaley_look.c presentation/whaley_story.c)
target_include_directories(whaley_look PUBLIC presentation)
target_link_libraries(whaley_look PUBLIC whaley_core)
target_compile_options(whaley_look PRIVATE ${whaley_options})

if(NOT MSVC)
    target_link_libraries(whaley_core PUBLIC m)
endif()

# Stadium supplies the window, controls, clock and raylib itself.
if(WHALEY_EMBEDDED_ONLY)
    return()
endif()

# What the front ends have in common: touches, scripts, recordings, the save file.
add_library(whaley_session STATIC frontends/common/session.c frontends/common/again.c)
target_include_directories(whaley_session PUBLIC frontends/common)
target_link_libraries(whaley_session PUBLIC whaley_look)
target_compile_options(whaley_session PRIVATE ${whaley_options})

# ---- runs in an SQLite file ----

# Mostly the compiler finds SQLite by itself, so that is what is tried first. On a Mac it is in Apple's SDK, where CMake
# doesn't always look, and where naming the folder of the headers can upset their order. Elsewhere it may be in a place of its
# own, which -DSQLite3_ROOT= tells. Without SQLite the front ends don't record, and all the rest is there.
option(WHALEY_SQLITE "Let the front ends record games in SQLite files, if there is SQLite" ON)
option(WHALEY_SQLITE_PORT "In a browser: record what happens, with the SQLite that Emscripten fetches" OFF)
set(whaley_sqlite "")
set(whaley_sqlite_include "")
set(whaley_sqlite_options "")
if(EMSCRIPTEN)
    # Nobody could look at a recorded game there, so the game's own page has none of it. The desks have their log: Ada/CMakeLists.txt.
    if(WHALEY_SQLITE_PORT)
        set(whaley_sqlite -sUSE_SQLITE3=1)
        set(whaley_sqlite_options -sUSE_SQLITE3=1)
    endif()
elseif(WHALEY_SQLITE)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/sqlite/sqlite.c" "#include <sqlite3.h>
#if SQLITE_VERSION_NUMBER < 3037000
#error SQLite is older than 3.37
#endif
int main(void) { return sqlite3_libversion_number() == 0; }
")
    if(NOT SQLite3_ROOT AND NOT DEFINED ENV{SQLite3_ROOT})
        try_compile(whaley_sqlite_works "${CMAKE_CURRENT_BINARY_DIR}/sqlite" "${CMAKE_CURRENT_BINARY_DIR}/sqlite/sqlite.c"
                    LINK_LIBRARIES sqlite3 OUTPUT_VARIABLE whaley_sqlite_said)
    endif()
    if(whaley_sqlite_works)
        set(whaley_sqlite sqlite3)
    else()
        find_package(SQLite3 3.37 QUIET)
        if(SQLite3_FOUND)
            set(whaley_sqlite "${SQLite3_LIBRARIES}")
            set(whaley_sqlite_include "${SQLite3_INCLUDE_DIRS}")
        endif()
    endif()
    unset(whaley_sqlite_works CACHE)             # the next time it may be another way
endif()
if(NOT whaley_sqlite)
    string(REGEX MATCH "[^\n]*(error|not found|cannot find)[^\n]*" whaley_sqlite_why "${whaley_sqlite_said}")
    if(NOT WHALEY_SQLITE)
        set(whaley_sqlite_why "it hasn't been asked, because WHALEY_SQLITE is OFF")
    endif()
    message(STATUS "No SQLite 3.37 here, so games can't be recorded: ${whaley_sqlite_why}")
    add_custom_target(gray-whale-c-runs
        COMMAND "${CMAKE_COMMAND}" -E echo "gray-whale-c-runs needs SQLite 3.37 or later, and the compiler doesn't find it:"
        COMMAND "${CMAKE_COMMAND}" -E echo "    ${whaley_sqlite_why}"
        COMMAND "${CMAKE_COMMAND}" -E echo "macOS has it in the Command Line Tools: xcode-select --install"
        COMMAND "${CMAKE_COMMAND}" -E echo "Debian and Ubuntu call it libsqlite3-dev, and Fedora sqlite-devel."
        COMMAND "${CMAKE_COMMAND}" -E echo "If it is in a place of its own, -DSQLite3_ROOT= tells cmake where."
        COMMAND "${CMAKE_COMMAND}" -E false VERBATIM)
else()
    # for the runs here, and for whoever else needs it: Ada/whaley/log.cmake and Cullen/CMakeLists.txt
    add_library(whaley_sqlite INTERFACE)
    target_include_directories(whaley_sqlite SYSTEM INTERFACE ${whaley_sqlite_include})
    target_compile_options(whaley_sqlite INTERFACE ${whaley_sqlite_options})
    target_link_libraries(whaley_sqlite INTERFACE ${whaley_sqlite})
    # schema.sql as a C string
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS runs/schema.sql)
    file(READ runs/schema.sql whaley_schema)
    string(REPLACE "\\" "\\\\" whaley_schema "${whaley_schema}")
    string(REPLACE "\"" "\\\"" whaley_schema "${whaley_schema}")
    string(REPLACE "\n" "\\n\"\n\"" whaley_schema "${whaley_schema}")
    file(CONFIGURE OUTPUT whaley_schema.h CONTENT "static const char whaley_schema[] =\n\"@whaley_schema@\";\n" @ONLY)
    add_library(whaley_runs STATIC runs/whaley_runs.c)
    target_include_directories(whaley_runs PUBLIC runs PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(whaley_runs PUBLIC whaley_session whaley_sqlite)
    target_compile_options(whaley_runs PRIVATE ${whaley_options})
    add_executable(gray-whale-c-runs runs/main.c)
    target_link_libraries(gray-whale-c-runs PRIVATE whaley_runs)
    target_compile_options(gray-whale-c-runs PRIVATE ${whaley_options})
    # What happens, for Ada, who teaches SQL on it: POTSLOP/ADA.md
    include("${CMAKE_CURRENT_SOURCE_DIR}/../Ada/whaley/log.cmake")
endif()

# ---- gray-whale-c-text, in a terminal ----

# It needs nothing but the C library, and stb_image, which comes with raylib.
set(whaley_stb "${CMAKE_CURRENT_SOURCE_DIR}/../Vendor/raylib/src/external")
if(UNIX AND NOT EMSCRIPTEN AND EXISTS "${whaley_stb}/stb_image.h")
    add_executable(gray-whale-c-text
        frontends/text/letters.c
        frontends/text/main.c
        frontends/text/picture.c
        frontends/text/screen.c)
    target_include_directories(gray-whale-c-text SYSTEM PRIVATE "${whaley_stb}")
    target_link_libraries(gray-whale-c-text PRIVATE whaley_session)
    if(TARGET whaley_runs)
        target_link_libraries(gray-whale-c-text PRIVATE whaley_runs whaley_log)
        target_compile_definitions(gray-whale-c-text PRIVATE WHALEY_RUNS)
    endif()
    target_compile_options(gray-whale-c-text PRIVATE ${whaley_options})
    # signals, terminals and clocks
    target_compile_definitions(gray-whale-c-text PRIVATE _POSIX_C_SOURCE=200809L _DEFAULT_SOURCE _DARWIN_C_SOURCE)
endif()

# ---- gray-whale-c-raylib, on the raylib the Stadium vendors ----

if(WHALEY_FRONTEND)
    include("${whaley_clooney}/cmake/raylib.cmake")
    stadium_raylib(ON)
    # What draws the game, and what is heard of it, for whoever has a window
    add_library(whaley_painter STATIC frontends/raylib/painter.c frontends/raylib/sounds.c)
    target_include_directories(whaley_painter PUBLIC frontends/raylib)
    target_link_libraries(whaley_painter PUBLIC whaley_look raylib)
    if(NOT MSVC)
        target_compile_options(whaley_painter PRIVATE -Wall)
    endif()
    if(EMSCRIPTEN)
        set_target_properties(whaley_painter PROPERTIES C_EXTENSIONS ON)            # sounds.c has EM_ASM, which needs the GNU dialect.
    endif()
    add_executable(gray-whale-c-raylib frontends/raylib/main.c)
    target_link_libraries(gray-whale-c-raylib PRIVATE whaley_session whaley_painter raylib)
    if(TARGET whaley_runs)
        target_link_libraries(gray-whale-c-raylib PRIVATE whaley_runs whaley_log)
        target_compile_definitions(gray-whale-c-raylib PRIVATE WHALEY_RUNS)
    endif()
    if(NOT MSVC)
        target_compile_options(gray-whale-c-raylib PRIVATE -Wall)
    endif()
    if(PLATFORM STREQUAL "Web")
        # EM_ASM needs the GNU dialect.
        set_target_properties(gray-whale-c-raylib PROPERTIES C_EXTENSIONS ON SUFFIX ".html")
        # The images and sound effects the game uses are packed into gray-whale-c-raylib.data. The two long music tracks, 25
        # MB together, are copied beside the page, and the browser streams them (music.js).
        file(GLOB whaley_web_files CONFIGURE_DEPENDS "${whaley_assets}/*.png" "${whaley_assets}/*.wav" "${whaley_assets}/*.mp3")
        list(FILTER whaley_web_files EXCLUDE REGEX "/[AB]\\.mp3$")
        set(whaley_shell "${CMAKE_CURRENT_SOURCE_DIR}/frontends/raylib/shell.html")
        set(whaley_web "${CMAKE_CURRENT_SOURCE_DIR}/frontends/raylib/web.js")
        set(whaley_music "${CMAKE_CURRENT_SOURCE_DIR}/frontends/raylib/music.js")
        set_target_properties(gray-whale-c-raylib PROPERTIES LINK_DEPENDS "${whaley_shell};${whaley_web};${whaley_music};${whaley_web_files}")
        target_link_options(gray-whale-c-raylib PRIVATE -sUSE_GLFW=3 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 -sMINIFY_HTML=0
                            "SHELL:--shell-file \"${whaley_shell}\"" "SHELL:--pre-js \"${whaley_web}\"" "SHELL:--pre-js \"${whaley_music}\"")
        foreach(file IN LISTS whaley_web_files)
            get_filename_component(name "${file}" NAME)
            # An @ in a file's own name is doubled.
            string(REPLACE "@" "@@" from "${file}")
            string(REPLACE "@" "@@" to "${name}")
            target_link_options(gray-whale-c-raylib PRIVATE "SHELL:--preload-file \"${from}@/resources/${to}\"")
        endforeach()
        add_custom_command(TARGET gray-whale-c-raylib POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${whaley_assets}/A.mp3" "${whaley_assets}/B.mp3"
                    "$<TARGET_FILE_DIR:gray-whale-c-raylib>")
    endif()
endif()

# ---- the tests ----

include(CTest)
if(BUILD_TESTING)
    add_executable(whaley_replay tests/replay.c)
    target_link_libraries(whaley_replay PRIVATE whaley_look)
    target_compile_options(whaley_replay PRIVATE ${whaley_options})
    if(EMSCRIPTEN)
        # Under node, with the files of this machine.
        target_link_options(whaley_replay PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    endif()

    # The traces are kept compressed, and unpacked into the build folder.
    find_program(WHALEY_GZIP gzip REQUIRED DOC "gzip, to unpack the traces")
    set(whaley_pictures "${whaley_recordings}/pictures.txt")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/traces")
    file(GLOB whaley_trace_files CONFIGURE_DEPENDS "${whaley_recordings}/traces/*.trace.gz")
    set(whaley_unpacked "")
    foreach(packed IN LISTS whaley_trace_files)
        get_filename_component(trace "${packed}" NAME_WLE)
        set(unpacked "${CMAKE_CURRENT_BINARY_DIR}/traces/${trace}")
        add_custom_command(OUTPUT "${unpacked}" COMMAND "${WHALEY_GZIP}" -dc "${packed}" > "${unpacked}" DEPENDS "${packed}" VERBATIM)
        list(APPEND whaley_unpacked "${unpacked}")
        get_filename_component(name "${trace}" NAME_WLE)
        add_test(NAME trace.${name} COMMAND whaley_replay --pictures "${whaley_pictures}" "${unpacked}")
    endforeach()
    add_custom_target(whaley_traces ALL DEPENDS ${whaley_unpacked})

    # What no recording of the original can check.
    add_executable(whaley_extras tests/extras.c)
    target_link_libraries(whaley_extras PRIVATE whaley_look)
    target_compile_options(whaley_extras PRIVATE ${whaley_options})
    if(EMSCRIPTEN)
        target_link_options(whaley_extras PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    endif()
    add_test(NAME extras COMMAND whaley_extras "${CMAKE_CURRENT_BINARY_DIR}/traces/level1-death-restart.trace")

    # What happens in every trace, held to the sounds that the original asked for: a jump, a coin, a flame, the goal.
    add_executable(whaley_words tests/words.c)
    target_link_libraries(whaley_words PRIVATE whaley_session)
    target_compile_options(whaley_words PRIVATE ${whaley_options})
    if(EMSCRIPTEN)
        target_link_options(whaley_words PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    endif()
    add_test(NAME words COMMAND whaley_words ${whaley_unpacked})

    # The same games once more, from what they were given, and at any moment of them.
    add_executable(whaley_again tests/again.c)
    target_link_libraries(whaley_again PRIVATE whaley_session)
    target_compile_options(whaley_again PRIVATE ${whaley_options})
    if(EMSCRIPTEN)
        target_link_options(whaley_again PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    endif()
    add_test(NAME again COMMAND whaley_again ${whaley_unpacked})
    add_test(NAME again.sizes COMMAND whaley_again --sizes ${whaley_unpacked})

    # The sizes in the game's world, for whoever makes the game.
    add_executable(whaley_world_test tests/world.c)
    target_link_libraries(whaley_world_test PRIVATE whaley_core)
    target_compile_options(whaley_world_test PRIVATE ${whaley_options})
    if(EMSCRIPTEN)
        target_link_options(whaley_world_test PRIVATE -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    endif()
    add_test(NAME world COMMAND whaley_world_test)

    # What today's look goes by: the whale's faces, the dance of the flames, and what trails from a jump. These tests are
    # assertions, which a release build would leave out.
    foreach(part expressions flames trails trail-width)
        add_executable(whaley_look_${part} tests/look/${part}.c)
        target_link_libraries(whaley_look_${part} PRIVATE whaley_look)
        target_compile_options(whaley_look_${part} PRIVATE ${whaley_options} $<IF:$<C_COMPILER_ID:MSVC>,/UNDEBUG,-UNDEBUG>)
        if(EMSCRIPTEN)
            target_link_options(whaley_look_${part} PRIVATE -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
        endif()
        add_test(NAME look.${part} COMMAND whaley_look_${part})
    endforeach()

    # The text front end in a terminal of its own, with somebody at it.
    if(TARGET gray-whale-c-text)
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            add_test(NAME terminal COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/terminal.py"
                     $<TARGET_FILE:gray-whale-c-text> "${whaley_assets}"
                     $<$<TARGET_EXISTS:whaley_runs>:$<TARGET_FILE:gray-whale-c-runs>>)
        endif()
    endif()

    # All traces in an SQLite file, where the state after every frame has to be the original's; the same games again from there,
    # and what the file says about the world held to the game; and the questions in runs/queries.
    if(TARGET whaley_runs)
        add_executable(whaley_scenes tests/runs.c)
        target_link_libraries(whaley_scenes PRIVATE whaley_runs)
        target_compile_options(whaley_scenes PRIVATE ${whaley_options})
        set(whaley_file "${CMAKE_CURRENT_BINARY_DIR}/runs.sqlite")
        add_test(NAME runs.new COMMAND "${CMAKE_COMMAND}" -E rm -f "${whaley_file}" "${whaley_file}-wal" "${whaley_file}-shm")
        add_test(NAME runs.import COMMAND gray-whale-c-runs "${whaley_file}" import ${whaley_unpacked})
        add_test(NAME runs.replay COMMAND gray-whale-c-runs "${whaley_file}" replay 1 3 7 33)
        add_test(NAME runs.scenes COMMAND whaley_scenes "${whaley_file}" 7)
        set_tests_properties(runs.new PROPERTIES FIXTURES_SETUP whaley_no_file)
        set_tests_properties(runs.import PROPERTIES FIXTURES_REQUIRED whaley_no_file FIXTURES_SETUP whaley_file)
        set_tests_properties(runs.replay runs.scenes PROPERTIES FIXTURES_REQUIRED whaley_file)
        # whaley_question(NAME "a regular expression that its answer matches" VALUE...)
        set(whaley_queries "${CMAKE_CURRENT_SOURCE_DIR}/runs/queries")
        function(whaley_question name answer)
            add_test(NAME runs.${name} COMMAND gray-whale-c-runs "${whaley_file}" sql "${whaley_queries}/${name}.sql" ${ARGN})
            set_tests_properties(runs.${name} PROPERTIES FIXTURES_REQUIRED whaley_file PASS_REGULAR_EXPRESSION "${answer}")
        endfunction()
        whaley_question(walls "^run +refresh +level +across +up\n$")
        whaley_question(flames "\n +1 +7 +5 +28 +odd +2 +0\n +3 +107 ")
        whaley_question(goals "\n +2 +568 +level2-playthrough +5:09.0 +181 +22 ")
        whaley_question(clock "ticks_late +turns +runs\n +0 +0 +1[0-9][0-9][0-9] +[0-9]+\n +1 +1 +87 +4\n +2 +2 .*\n +5 +5 +4 +1\n$")
        whaley_question(steps "\n +18 +884 +3 +883 +412.0 +1102.0 +2 +began +160.0 +336.0 +0.0 +-1.0 +2 " 18)
        whaley_question(path "\n#W  ######\n#   ######\n#   ######\n##########\n$" 14)
        whaley_question(moment "^line *\n#                  #\n#  [$]            [$]  #\n#                  #\n#                  #\n#'      \\^ " 18 900)
        whaley_question(recorded-runs "\n +62 +1[0-9][0-9][0-9]\n$")
        set_tests_properties(runs.recorded-runs PROPERTIES DEPENDS runs.replay)          # it writes, and readers come first
        # who has played, and who has helped, is what a script says: tests/guarded.txt
        if(TARGET gray-whale-c-text)
            set(guarded "${CMAKE_CURRENT_BINARY_DIR}/guarded.sqlite")
            add_test(NAME runs.nobody COMMAND "${CMAKE_COMMAND}" -E rm -f "${guarded}" "${guarded}-wal" "${guarded}-shm")
            add_test(NAME runs.guarded COMMAND gray-whale-c-text --words --script "${CMAKE_CURRENT_SOURCE_DIR}/tests/guarded.txt"
                     --record "${guarded}")
            add_test(NAME runs.help COMMAND gray-whale-c-runs "${guarded}" sql "${whaley_queries}/help.sql")
            set_tests_properties(runs.nobody PROPERTIES FIXTURES_SETUP whaley_nobody)
            set_tests_properties(runs.guarded PROPERTIES FIXTURES_REQUIRED whaley_nobody FIXTURES_SETUP whaley_guarded)
            set_tests_properties(runs.help PROPERTIES FIXTURES_REQUIRED whaley_guarded
                PASS_REGULAR_EXPRESSION "\n +1 +1 +somebody +0:02 +alive +3 +2 +0 +2 +1 +1\n$")
        endif()
    endif()

    # cmake --build build/c --target record-pictures: what is drawn now becomes what is on record.
    add_custom_target(record-pictures
        COMMAND whaley_replay --record-pictures "${whaley_pictures}" ${whaley_unpacked}
        DEPENDS whaley_traces COMMENT "Recording what is drawn in every trace" VERBATIM)

    # The search that found the long scenarios (POSIX only).
    if(UNIX AND NOT EMSCRIPTEN)
        add_executable(whaley_autoplay EXCLUDE_FROM_ALL tests/tools/autoplay.c)
        target_link_libraries(whaley_autoplay PRIVATE whaley_core)
        set_target_properties(whaley_autoplay PROPERTIES C_EXTENSIONS ON)
    endif()

    if(WHALEY_FRONTEND AND PLATFORM STREQUAL "Memory")
        # The whole front end without a window, on raylib's software renderer: a recorded game in either look. Xcode adds the last two.
        foreach(look 2010 2026)
            add_test(NAME frontend.${look} COMMAND gray-whale-c-raylib --resources "${whaley_assets}" --look ${look}
                     --trace "${CMAKE_CURRENT_BINARY_DIR}/traces/app-life-level.trace" -NSDocumentRevisionsDebugMode YES)
        endforeach()
    endif()
endif()
