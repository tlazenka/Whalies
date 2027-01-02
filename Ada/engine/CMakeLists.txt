# Ada's machine: ada-engine, which is for a terminal, and the tests.
#
#   cmake -S Ada/engine -B build/engine && cmake --build build/engine && ctest --test-dir build/engine
#
# POTSLOP/ADA-TEACHES-ADA.md has the rest. Whether the machine does the same as the one in Idris, which has
# written cards.h, is a test of its own: make -C Idris engine.

cmake_minimum_required(VERSION 3.20)
project(AdaEngine VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

# The whale is that of Gray Whale in C, which has its options and tests, too: WHALEY_WARNINGS_AS_ERRORS and WHALEY_SANITIZE count
# here as well. It isn't asked for SQLite, as nothing is recorded here.
include(CTest)
set(engine_testing "${BUILD_TESTING}")
set(BUILD_TESTING OFF)
option(WHALEY_SQLITE "Let the front ends record games in SQLite files, if there is SQLite" OFF)
add_subdirectory(../../C whaley EXCLUDE_FROM_ALL)
set(BUILD_TESTING "${engine_testing}")
get_target_property(engine_options whaley_session COMPILE_OPTIONS)
if(WHALEY_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# The machine by itself takes nothing but the C library, and neither does the translator.
add_library(ada_engine STATIC engine.c look.c numbers.c reader.c types.c pc.c processor.c
            translator.c ada_scan.c ada_parse.c ada_check.c ada_punch.c)
target_include_directories(ada_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ada_engine PRIVATE ${engine_options})

add_executable(ada-engine main.c whale.c)
target_link_libraries(ada-engine PRIVATE ada_engine whaley_session)
target_compile_options(ada-engine PRIVATE ${engine_options})
target_compile_definitions(ada-engine PRIVATE _POSIX_C_SOURCE=200809L)      # whether there is a terminal

# ---- the tests ----

if(BUILD_TESTING)
    add_executable(ada_engine_test tests/test.c)
    target_link_libraries(ada_engine_test PRIVATE ada_engine)
    target_compile_options(ada_engine_test PRIVATE ${engine_options})
    add_test(NAME cards COMMAND ada_engine_test)

    # The processor of the PC against the one that this runs on
    add_executable(ada_processor_test tests/processor.c)
    target_link_libraries(ada_processor_test PRIVATE ada_engine)
    target_compile_options(ada_processor_test PRIVATE ${engine_options})
    target_compile_definitions(ada_processor_test PRIVATE _POSIX_C_SOURCE=200809L)      # sigaction
    add_test(NAME processor COMMAND ada_processor_test)

    # Programs that are made up, in which every card there is gets done. What they do is for make -C Idris engine to look at.
    add_executable(ada_engine_same tests/same.c tests/made_up.c tests/made_up_ada.c)
    target_link_libraries(ada_engine_same PRIVATE ada_engine)
    target_compile_options(ada_engine_same PRIVATE ${engine_options})
    add_test(NAME made-up COMMAND sh -c "\"$1\" made-up 1 1000 | \"$1\" > made-up.txt" sh $<TARGET_FILE:ada_engine_same>)

    # What the translator takes and refuses, and what comes of it
    add_executable(ada_translator_test tests/translator.c tests/made_up_ada.c)
    target_link_libraries(ada_translator_test PRIVATE ada_engine)
    target_compile_options(ada_translator_test PRIVATE ${engine_options})
    add_test(NAME translator COMMAND ada_translator_test "${CMAKE_CURRENT_SOURCE_DIR}/programs")

    # engine_program(FILE "how it has to end"), in cards or in Ada
    function(engine_program file ends)
        add_test(NAME program.${file} COMMAND ada-engine "${CMAKE_CURRENT_SOURCE_DIR}/programs/${file}")
        set_tests_properties(program.${file} PROPERTIES PASS_REGULAR_EXPRESSION "${ends}")
    endfunction()
    engine_program(climb.cards "\n 3\nDone, after 50 cards\\. The whale is 11 tiles up\\. Coins left: 37\\.\n$")
    engine_program(countdown.cards "\n 3\n.*\n 2\n.*\n 1\n.*\nDone, after 31 cards\\. The whale is 10 tiles up\\. Coins left: 37\\.\n$")
    engine_program(four-coins.cards "\nDone, after 38 cards\\. The whale is 8 tiles up\\. Coins left: 34\\.\n$")
    engine_program(burnt.cards "burnt\\.cards:10: WAIT has raised BURNT, after 26 cards\\. The whale is 9 tiles up\\. Coins left: 38\\.\n$")
    engine_program(hop.cards "\nDone, after 67 cards\\. The whale is 11 tiles up\\. Coins left: 37\\.\n$")
    engine_program(two-hops.cards "\nDone, after 92 cards\\. The whale is 10 tiles up\\. Coins left: 37\\.\n$")
    engine_program(a-world.cards "\n#\\$       #   #\\$       #\n#        #   #        #\n#        #   #    W   #\n#\\^ \\$   ###   #\\^     ###\n.*\n#W  ######   #   ######\n.*\nDone, after 57028 cards\\. The whale is 11 tiles up\\. Coins left: 37\\.\n$")
    engine_program(climb.adb "\n 3\nDone, after 50 cards\\. The whale is 11 tiles up\\. Coins left: 37\\.\n$")
    engine_program(four_coins.adb "\nDone, after 38 cards\\. The whale is 8 tiles up\\. Coins left: 34\\.\n$")
    engine_program(burnt.adb "burnt\\.adb:10:7: WAIT has raised BURNT, after 26 cards\\. The whale is 9 tiles up\\. Coins left: 38\\.\n$")
    engine_program(operations.adb "\n 6\\. PAUSE\nDone, after 249 cards\\. The whale is 10 tiles up\\. Coins left: 37\\.\n$")
    engine_program(forgotten.adb "^[^\n]*forgotten\\.adb:11:7: There is no \"when\" for Pause\\. \"when others\" is for the rest\\.\n          case Op is\n          \\^\\^\\^\\^\n$")
    engine_program(muddle.cards "^[^\n]*muddle\\.cards:9: ADD_INTEGER takes two numbers from the stack, and finds a number and a truth\\.\n$")

    # Somebody at a terminal, and the finger in another version of the game
    if(TARGET gray-whale-c-text)
        add_executable(ada_engine_terminal tests/terminal.c)
        target_compile_options(ada_engine_terminal PRIVATE ${engine_options})
        target_compile_definitions(ada_engine_terminal PRIVATE _XOPEN_SOURCE=700 _DEFAULT_SOURCE)
        add_dependencies(ada_engine_terminal gray-whale-c-text)
        add_test(NAME terminal COMMAND ada_engine_terminal $<TARGET_FILE:ada-engine> $<TARGET_FILE:gray-whale-c-text>
                 "${CMAKE_CURRENT_SOURCE_DIR}/programs" "${CMAKE_CURRENT_SOURCE_DIR}/../../Assets")
    endif()
endif()
