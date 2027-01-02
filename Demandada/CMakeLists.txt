# Demandada, our variant of Pascal: the translator, the program that runs what it translates, and the tests.
#
#   cmake -S Demandada -B build/demandada && cmake --build build/demandada && ctest --test-dir build/demandada
#
# The machine for which it translates is in ../Ada/engine. POTSLOP/DEMANDADA.md has the rest.

cmake_minimum_required(VERSION 3.20)
project(Demandada VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

# The machine brings Gray Whale in C, and that brings raylib, whose PLATFORM is Desktop for a window, or Memory for none. Their options count
# here as well: WHALEY_WARNINGS_AS_ERRORS and WHALEY_SANITIZE.
include(CTest)
set(demandada_testing "${BUILD_TESTING}")
set(BUILD_TESTING OFF)
set(WHALEY_FRONTEND ON)
add_subdirectory(../Ada/engine engine EXCLUDE_FROM_ALL)
set(BUILD_TESTING "${demandada_testing}")
get_target_property(demandada_options ada_engine COMPILE_OPTIONS)
if(WHALEY_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# The translator takes nothing but the C library and the machine.
include(../Ada/embed.cmake)
set(demandada_dir "../Demandada")
ada_embed(${demandada_dir}/units/SYSTEM.PAS system_pas)
ada_embed(${demandada_dir}/units/DOS.PAS dos_pas)
ada_embed(${demandada_dir}/units/POLYGONS.PAS polygons_pas)
ada_embed(${demandada_dir}/units/SPRITES.PAS sprites_pas)
set(demandada_units ${ada_headers})
add_library(demandada_translator STATIC translate.c scan.c declare.c say.c assemble.c punch.c units.c words.c ${demandada_units})
target_include_directories(demandada_translator PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${ada_made}")
target_link_libraries(demandada_translator PUBLIC ada_engine)
target_compile_options(demandada_translator PRIVATE ${demandada_options})

# The PC in the command has a ROM: the model that writes sprites. It is in ../Sprites, with a command of its own.
add_subdirectory(../Sprites sprites)
set(ada_headers "")
ada_embed(../Sprites/sprites.rom sprites_rom)
set(demandada_rom ${ada_headers})
ada_embed(lovelace/assets/fonts/code.otf code_otf)
add_executable(demandada main.c window.c ${ada_headers})
target_include_directories(demandada PRIVATE "${ada_made}")
target_link_libraries(demandada PRIVATE demandada_translator raylib $<$<PLATFORM_ID:Linux>:m>)
target_compile_options(demandada PRIVATE ${demandada_options})

# Scripts for another program, and Gray Whale as the first one that has them
add_library(demandada_script STATIC script.c)
target_include_directories(demandada_script PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(demandada_script PUBLIC demandada_translator)
target_compile_options(demandada_script PRIVATE ${demandada_options})
set(ada_headers "")
ada_embed(${demandada_dir}/scripts/WHALEY.PAS whaley_pas)
add_executable(demandada-whale whaley.c whaley_unit.c ../Ada/engine/whale.c ${ada_headers})
target_include_directories(demandada-whale PRIVATE "${ada_made}")
target_link_libraries(demandada-whale PRIVATE demandada_script whaley_session)
target_compile_options(demandada-whale PRIVATE ${demandada_options})

# ---- the tests ----

if(BUILD_TESTING)
    add_executable(demandada_language_test tests/language.c)
    target_link_libraries(demandada_language_test PRIVATE demandada_translator)
    target_compile_options(demandada_language_test PRIVATE ${demandada_options})
    add_test(NAME language COMMAND demandada_language_test)
    add_test(NAME language.changed COMMAND demandada_language_test --changed 2000)

    # Whoever shows a text cuts it into the same words as the translator, also while it is written.
    file(GLOB demandada_texts CONFIGURE_DEPENDS units/*.PAS games/*.PAS scripts/*.PAS tests/*.pas ../SlopBlaster/games/snow-nose/story/*.PAS)
    add_executable(demandada_words_test tests/words.c)
    target_link_libraries(demandada_words_test PRIVATE demandada_translator)
    target_compile_options(demandada_words_test PRIVATE ${demandada_options})
    add_test(NAME words COMMAND demandada_words_test ${demandada_texts})

    add_executable(demandada_script_test tests/script.c)
    target_link_libraries(demandada_script_test PRIVATE demandada_script)
    target_compile_options(demandada_script_test PRIVATE ${demandada_options})
    add_test(NAME script COMMAND demandada_script_test)
    # The finger has to do the same for these scripts as for the programs in Ada that they are made after, to the point and to the tick.
    add_dependencies(demandada-whale ada-engine)
    foreach(pair "CLIMB:climb" "FOURCOIN:four_coins")
        string(REPLACE ":" ";" pair ${pair})
        list(GET pair 0 script)
        list(GET pair 1 program)
        add_test(NAME whale.${script} COMMAND sh -c "\"$1\" --finger \"$3.ours\" \"$2\" && \"$4\" --script \"$3.adas\" \"$5\" && cmp \"$3.ours\" \"$3.adas\"" sh
                 $<TARGET_FILE:demandada-whale> "${CMAKE_CURRENT_SOURCE_DIR}/scripts/${script}.PAS" whale.${script} $<TARGET_FILE:ada-engine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/../Ada/engine/programs/${program}.adb")
    endforeach()
    add_test(NAME whale.two COMMAND demandada-whale "${CMAKE_CURRENT_SOURCE_DIR}/scripts/CLIMB.PAS" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/HEIGHTS.PAS")
    set_tests_properties(whale.two PROPERTIES PASS_REGULAR_EXPRESSION "10 tiles up, and 37 coins are left\n3 taps\nThe whale is 11 tiles up. Coins left: 37.")

    # The two games, played to their end. What has been pressed gets into a log, and with that they are run once more in another way. The longest
    # session is left out where everything takes ten times as long.
    set(demandada_sessions --all)
    if(WHALEY_SANITIZE)
        set(demandada_sessions "")
    endif()
    add_executable(demandada_games tests/games.c ${demandada_rom})
    add_dependencies(demandada_games demandada)                    # Both take the same ROM, and it is made only once.
    target_include_directories(demandada_games PRIVATE "${ada_made}")
    target_link_libraries(demandada_games PRIVATE demandada_translator)
    target_compile_options(demandada_games PRIVATE ${demandada_options})
    add_test(NAME games COMMAND demandada_games "${CMAKE_CURRENT_SOURCE_DIR}/games" --log games.log ${demandada_sessions})
    set_tests_properties(games PROPERTIES FIXTURES_SETUP played)

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME games.again COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/again.py" "${CMAKE_CURRENT_SOURCE_DIR}/games" games.log)
        set_tests_properties(games.again PROPERTIES FIXTURES_REQUIRED played)
        # Whether the unit SPRITES writes the same by the model as its program in C
        add_test(NAME sprites.again COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/../Sprites/tests/test.py"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../Sprites/sprites.rom" $<TARGET_FILE:sprites> $<TARGET_FILE:demandada>)
        add_test(NAME made-up COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/made_up.py" $<TARGET_FILE:demandada> --programs 50)
    endif()

    # Without a window, and with one that nobody sees
    add_test(NAME print COMMAND demandada --print "${CMAKE_CURRENT_SOURCE_DIR}/tests/hello.pas")
    set_tests_properties(print PROPERTIES PASS_REGULAR_EXPRESSION "^Hello\\.\n$")
    add_test(NAME wrong COMMAND demandada --print "${CMAKE_CURRENT_SOURCE_DIR}/tests/wrong.pas")
    set_tests_properties(wrong PROPERTIES PASS_REGULAR_EXPRESSION "^[^\n]*wrong\\.pas:4:11: There is no name\\.\n  writeln\\(name\\);\n          \\^\\^\\^\\^\n$")
    if(PLATFORM STREQUAL "Memory")
        foreach(game BUBBLE BOBBLE)
            add_test(NAME window.${game} COMMAND demandada --key space=ctrl --frames 90 "${CMAKE_CURRENT_SOURCE_DIR}/games/${game}.PAS")
        endforeach()
    endif()
endif()
