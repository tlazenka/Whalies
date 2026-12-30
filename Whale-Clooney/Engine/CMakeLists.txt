# The Stadium engine: the portable C core (simulation, recordings, scripted hands), the stadium and whalekart
# commands, the .glb writer and the bake of the skin packages' static art, and the tests that replay every Swift
# fixture and control pin and check the committed assets.
#
#   cmake -S Whale-Clooney/Engine -B build && cmake --build build && ctest --test-dir build --output-on-failure

cmake_minimum_required(VERSION 3.20)
project(StadiumEngine VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(STADIUM_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(STADIUM_SANITIZE "Build with the address and undefined-behaviour sanitizers" OFF)
option(STADIUM_BUILD_TOOLS "Build the stadium, whalekart and stadium-bake commands" ON)
option(STADIUM_RAYLIB "Check the .glb assets with the vendored raylib 6.2's cgltf" ON)
option(STADIUM_PREVIEW "Build raylib (software renderer, no window) and stadium-preview, which renders the assets" OFF)
option(STADIUM_FRONTEND "Build raylib, the raylib front end, whale-clooney and (on PLATFORM Memory) stadium-frames" OFF)
option(STADIUM_DESKS "Let the billboard lead to the desks of Ada Lovelace and Countee Cullen, if there is SQLite" ON)

if(MSVC)
    set(stadium_warnings /W4)
    if(STADIUM_WARNINGS_AS_ERRORS)
        list(APPEND stadium_warnings /WX)
    endif()
else()
    # The simulation is integer-only; floating point formats text. No fused multiply-adds keeps that text identical
    # across compilers and architectures.
    set(stadium_warnings -Wall -Wextra -Wpedantic -Wshadow -ffp-contract=off)
    if(STADIUM_WARNINGS_AS_ERRORS)
        list(APPEND stadium_warnings -Werror)
    endif()
    if(STADIUM_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

add_library(stadium_core STATIC
    core/src/base.c
    core/src/kart.c
    core/src/crowd.c
    core/src/ballgame.c
    core/src/season2026.c
    core/src/ride.c
    core/src/game.c
    core/src/json.c
    core/src/record.c
    core/src/script.c)
target_include_directories(stadium_core PUBLIC core/include)
target_compile_options(stadium_core PRIVATE ${stadium_warnings})
if(NOT MSVC)
    target_link_libraries(stadium_core PUBLIC m)
endif()

# FieldConstruction, the Swift app's C library that builds the Field package's art, compiled from its own sources. It
# is not this project's code: its warnings stay warnings. No fused multiply-adds, so a bake gives the same bytes
# with every compiler and on every architecture whose maths library rounds alike.
file(GLOB field_construction_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../Sources/FieldConstruction/*.c)
add_library(field_construction STATIC ${field_construction_sources})
target_include_directories(field_construction PUBLIC ../Sources/FieldConstruction/include)
if(NOT MSVC)
    target_compile_options(field_construction PRIVATE -Wall -Wextra -ffp-contract=off)
    target_link_libraries(field_construction PUBLIC m)
endif()

# Share the standalone game's portable libraries without building a second app or raylib. The desks behind the billboard need its
# event log, too, which is in an SQLite file. A browser has none.
set(whaley_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../C")
set(whaley_assets "${CMAKE_CURRENT_SOURCE_DIR}/../../Assets")
if(STADIUM_DESKS AND STADIUM_FRONTEND AND STADIUM_BUILD_TOOLS AND NOT EMSCRIPTEN AND NOT MSVC)
    set(WHALEY_EMBEDDED_ONLY OFF)
    set(WHALEY_FRONTEND OFF)
else()
    set(WHALEY_EMBEDDED_ONLY ON)
endif()
set(BUILD_TESTING OFF)                             # Its tests are its own.
add_subdirectory("${whaley_dir}" whaley EXCLUDE_FROM_ALL)
unset(BUILD_TESTING)

# The presentation the ride needs (milestone 3a), ported from StadiumKit with no renderer: the cameras, the picture
# map, the bubbles as drawn, the cart's pose and pieces, the mascots and their motion, and the play session.
add_library(stadium_presentation STATIC presentation/src/scene.c presentation/src/ride.c presentation/src/cart.c presentation/src/billboard.c
    presentation/src/mascots.c presentation/src/ride_scene.c presentation/src/session.c presentation/src/jumbotron.c presentation/src/variation.c
    presentation/src/deliveries.c presentation/src/thought.c presentation/src/canvas.c presentation/src/wear.c
    presentation/src/access.c presentation/src/view.c presentation/src/phone.c presentation/src/rulebook.c presentation/src/audio.c)
target_include_directories(stadium_presentation PUBLIC presentation/include)
target_link_libraries(stadium_presentation PUBLIC stadium_core field_construction whaley_look)
target_compile_options(stadium_presentation PRIVATE ${stadium_warnings})

# The .glb writer (no dependencies beyond the core's JSON) and the bake of a package's static art.
add_library(stadium_assets STATIC assets/src/glb.c assets/src/bake.c assets/src/people.c assets/src/seating.c
    assets/src/wheelchair.c assets/src/wear.c assets/src/art.c assets/src/daylight.c assets/src/terrace.c assets/src/grounds.c assets/src/outfield.c
    assets/src/shirt.c assets/src/shapes.c assets/src/stacked.c
    assets/src/features.c assets/src/hands.c assets/src/collectible.c assets/src/bake_mascots.c assets/src/skin.c)
target_include_directories(stadium_assets PUBLIC assets/include)
target_link_libraries(stadium_assets PUBLIC stadium_core field_construction stadium_presentation)
target_compile_options(stadium_assets PRIVATE ${stadium_warnings})

# The people's presentation (milestone 3b), ported from StadiumKit with no renderer: the cast and the seat plan, each
# spectator's and athlete's pose, frame and hand targets, their kit and marks, the collectible and the ball. It poses
# with the people's rig (stadium/people.h), so it sits on the assets library.
add_library(stadium_cast STATIC presentation/src/cast.c presentation/src/spectators.c presentation/src/field_cast.c
    presentation/src/fans.c presentation/src/shots.c presentation/src/coverage.c presentation/src/infield.c presentation/src/board.c presentation/src/handset.c
    presentation/src/appearance.c)
target_include_directories(stadium_cast PUBLIC presentation/include)
target_link_libraries(stadium_cast PUBLIC stadium_assets stadium_presentation)
target_compile_options(stadium_cast PRIVATE ${stadium_warnings})

set(stadium_field_package "${CMAKE_CURRENT_SOURCE_DIR}/../Sources/StadiumKit/Resources/Skins/field")
set(stadium_field_assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets/field")
set(stadium_shapes_package "${CMAKE_CURRENT_SOURCE_DIR}/../Sources/StadiumKit/Resources/Skins/shapes")
set(stadium_shapes_assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets/shapes")
set(stadium_mascots_assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets/mascots")

# raylib 6.2, vendored in Vendor/raylib and checked against its record and pinned digest (cmake/raylib.cmake).
if(STADIUM_RAYLIB OR STADIUM_PREVIEW OR STADIUM_FRONTEND)
    include(cmake/raylib.cmake)
    if(STADIUM_PREVIEW OR STADIUM_FRONTEND)
        stadium_raylib(ON)
    else()
        stadium_raylib(OFF)
    endif()
endif()

# The raylib front end (milestone 3a): the ride drawn on the C core with the .glb art.
if(STADIUM_FRONTEND)
    # Gray Whale's painter, for the Jumbotron and for the desks
    add_library(whaley_painter STATIC "${whaley_dir}/frontends/raylib/painter.c")
    target_include_directories(whaley_painter PUBLIC "${whaley_dir}/frontends/raylib")
    target_link_libraries(whaley_painter PUBLIC whaley_look raylib)
    target_compile_options(whaley_painter PRIVATE ${stadium_warnings})
    add_library(stadium_frontend STATIC frontend/src/frontend.c frontend/src/people.c frontend/src/stands.c frontend/src/wear.c frontend/src/overlays.c
        frontend/src/billboard.c frontend/src/sound.c frontend/src/music.c frontend/src/lighting.c
        frontend/src/saturn.c frontend/src/saturn_car.c frontend/src/saturn_park.c frontend/src/saturn_cast.c
        frontend/src/saturn_board.c frontend/src/saturn_chyron.c frontend/src/saturn_mound.c)
    target_include_directories(stadium_frontend PUBLIC frontend/include)
    if(NOT PLATFORM STREQUAL "Web")
        target_compile_definitions(stadium_frontend PRIVATE SC_WHALEY_ASSETS="${whaley_assets}")
    endif()
    target_link_libraries(stadium_frontend PUBLIC raylib stadium_cast stadium_presentation stadium_assets PRIVATE whaley_painter)
    if(NOT PLATFORM STREQUAL "Web")
        # The sound's lock (frontend/src/sound.c); on the web the one thread needs none, and Emscripten's stubs serve.
        find_package(Threads REQUIRED)
        target_link_libraries(stadium_frontend PUBLIC Threads::Threads)
    endif()
    target_compile_options(stadium_frontend PRIVATE ${stadium_warnings})
endif()

# Ada Lovelace teaches SQL, and Counter and Countee: the desks behind the billboard (tools/desks.c)
if(TARGET whaley_log)
    set(BUILD_TESTING OFF)
    add_subdirectory(../../Ada ada EXCLUDE_FROM_ALL)
    unset(BUILD_TESTING)
elseif(STADIUM_DESKS AND STADIUM_FRONTEND)
    message(STATUS "The billboard leads nowhere, as there is no SQLite for the desks behind it.")
endif()

# A committed bake is checked byte for byte on Linux, whose maths library baked it, and within 1e-5 elsewhere.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(stadium_bake_tolerance 0.0)
else()
    set(stadium_bake_tolerance 1e-5)
endif()

if(STADIUM_BUILD_TOOLS)
    add_executable(stadium-bake tools/bake.c)
    target_link_libraries(stadium-bake PRIVATE stadium_assets)
    target_compile_options(stadium-bake PRIVATE ${stadium_warnings})
    if(STADIUM_PREVIEW)
        add_executable(stadium-preview tools/preview.c)
        target_link_libraries(stadium-preview PRIVATE stadium_assets raylib)
        target_compile_options(stadium-preview PRIVATE ${stadium_warnings})
    endif()

    if(STADIUM_FRONTEND)
        add_executable(whale-clooney tools/play.c)
        target_link_libraries(whale-clooney PRIVATE stadium_frontend)
        target_compile_options(whale-clooney PRIVATE ${stadium_warnings})
        if(TARGET ada)
            target_sources(whale-clooney PRIVATE tools/desks.c)
            target_link_libraries(whale-clooney PRIVATE ada)
            target_compile_definitions(whale-clooney PRIVATE STADIUM_DESKS)
        endif()
        if(PLATFORM STREQUAL "Web")
            # Emscripten builds the preloaded .data at link time. Track edits to each file
            # and changes to the file list, including removals and additions with old timestamps.
            set(stadium_shell "${CMAKE_CURRENT_SOURCE_DIR}/frontend/shell.html")
            file(GLOB_RECURSE stadium_web_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../Assets/*")
            # Only the in-level artwork and effects. Keep the standalone menu and music out of the ride.
            set(whaley_files level1.png level2.png level3.png level4.png level5.png level6.png
                bubble01.png goal01.png coin.png scanlines.png whaley-expressions.png
                whaleland-tileset.png whaleland-tileset2.png whaleland-tileset3.png
                whaleland-flame01.png whaleland-flame02.png whaleland-spout.png
                bounce01.wav jump01.wav coin01.wav flame01.wav goal01.wav)
            foreach(name IN LISTS whaley_files)
                list(APPEND stadium_web_files "${whaley_assets}/${name}")
                target_link_options(whale-clooney PRIVATE "SHELL:--preload-file \"${whaley_assets}/${name}@/assets/whaley/${name}\"")
            endforeach()
            set(stadium_web_list "${CMAKE_CURRENT_BINARY_DIR}/whale-clooney-assets.txt")
            file(CONFIGURE OUTPUT "${stadium_web_list}" CONTENT "@stadium_web_files@" @ONLY)
            set_target_properties(whale-clooney PROPERTIES SUFFIX ".html"
                                  LINK_DEPENDS "${stadium_shell};${stadium_web_files};${stadium_web_list}")
            # The JSON reader alone uses a 64 KiB block. Heap growth does not grow the WebAssembly stack.
            target_link_options(whale-clooney PRIVATE -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 -sUSE_GLFW=3
                                --shell-file "${stadium_shell}" --preload-file "${CMAKE_CURRENT_SOURCE_DIR}/../Assets@/assets")
        endif()
        if(PLATFORM STREQUAL "Memory")
            add_executable(stadium-frames tools/frames.c)
            target_link_libraries(stadium-frames PRIVATE stadium_frontend)
            target_compile_options(stadium-frames PRIVATE ${stadium_warnings})
        endif()
    endif()

    # The skin contract's validator, as the app stages a package (milestone 4a).
    add_executable(stadium-skin tools/skin.c)
    target_link_libraries(stadium-skin PRIVATE stadium_assets)
    target_compile_options(stadium-skin PRIVATE ${stadium_warnings})

    add_executable(stadium tools/stadium.c tools/cli.c)
    target_link_libraries(stadium PRIVATE stadium_core)
    target_compile_options(stadium PRIVATE ${stadium_warnings})

    add_executable(whalekart tools/whalekart.c tools/cli.c)
    target_link_libraries(whalekart PRIVATE stadium_core)
    target_compile_options(whalekart PRIVATE ${stadium_warnings})
endif()

include(CTest)
if(BUILD_TESTING)
    set(stadium_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    add_executable(stadium_core_tests
        tests/main.c
        tests/trace.c
        tests/test_base.c
        tests/test_kart.c
        tests/test_crowd.c
        tests/test_ballgame.c
        tests/test_record.c
        tests/test_game.c
        tests/test_controls.c
        tests/test_rules.c
        tests/test_rules_pitcher.c)
    target_include_directories(stadium_core_tests PRIVATE tests)
    target_link_libraries(stadium_core_tests PRIVATE stadium_core)
    target_compile_options(stadium_core_tests PRIVATE ${stadium_warnings})
    target_compile_definitions(stadium_core_tests PRIVATE STADIUM_TESTS_DIR="${stadium_fixtures}")
    foreach(suite base kart crowd ballgame record game controls rules)
        add_test(NAME core.${suite} COMMAND stadium_core_tests "${stadium_fixtures}" ${suite})
    endforeach()
    # The writer, and the Field bake checked against FieldConstruction and against the committed assets.
    set(stadium_scratch "${CMAKE_CURRENT_BINARY_DIR}/scratch")
    file(MAKE_DIRECTORY "${stadium_scratch}/package" "${stadium_scratch}/bake")
    add_executable(stadium_assets_tests tests/assets_main.c tests/swift_source.c tests/test_glb.c tests/test_bake.c tests/test_people.c
        tests/test_places.c tests/test_shapes.c)
    target_include_directories(stadium_assets_tests PRIVATE tests)
    target_link_libraries(stadium_assets_tests PRIVATE stadium_assets field_construction)
    target_compile_options(stadium_assets_tests PRIVATE ${stadium_warnings})
    target_compile_definitions(stadium_assets_tests PRIVATE STADIUM_ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/.."
                                                            STADIUM_SCRATCH_DIR="${stadium_scratch}"
                                                            STADIUM_BAKE_TOLERANCE=${stadium_bake_tolerance})
    foreach(suite glb bake people places shapes)
        add_test(NAME assets.${suite} COMMAND stadium_assets_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." "${stadium_scratch}" ${suite})
    endforeach()
    # The people's presentation (milestone 3b), held to the recorded seat plan and StadiumKit's own tests, and pinned.
    add_executable(stadium_cast_tests tests/cast_main.c tests/swift_source.c tests/test_cast.c tests/test_fans.c tests/test_shots.c
        tests/test_skin.c tests/test_board.c tests/test_phone.c tests/test_sound.c tests/test_appearance.c)
    target_include_directories(stadium_cast_tests PRIVATE tests)
    target_link_libraries(stadium_cast_tests PRIVATE stadium_cast)
    target_compile_options(stadium_cast_tests PRIVATE ${stadium_warnings})
    target_compile_definitions(stadium_cast_tests PRIVATE STADIUM_ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/.." STADIUM_SCRATCH_DIR="${stadium_scratch}")
    foreach(suite plan spectators field pins deliveries fans swift shots portraits canvas jumbotron)
        add_test(NAME cast.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite})
    endforeach()
    # The board's other programmes and its overlays (milestone 5a), against StadiumKit's own tests, and pinned.
    foreach(suite coverage cuts overlays framed broadcast)
        add_test(NAME board.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite})
    endforeach()
    # The fan's phone over the ride (milestone 5b), against StadiumKit's own tests, and pinned; its placeholder is the
    # construction sign that the owner gave for it, byte for byte (Records/phone-screen.txt).
    foreach(suite phone handset dialling)
        add_test(NAME phone.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite})
    endforeach()
    add_test(NAME phone.placeholder COMMAND ${CMAKE_COMMAND} -E sha256sum "${CMAKE_CURRENT_SOURCE_DIR}/../Assets/phone/screen.png")
    set_tests_properties(phone.placeholder PROPERTIES PASS_REGULAR_EXPRESSION
                         "^14a41c9ca61f0726dfdd4ccc9ddfe1109c97d424f99657375e88c2d1dd70b919 ")
    # The sound (milestone 5d): the cues, the palettes and every synthesized sound against StadiumKit's own tests and
    # its lines, the mixer, and the Swift pinned.
    foreach(suite cues tones mixer soundtrack)
        add_test(NAME sound.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite})
    endforeach()
    # Skin switching (milestone 6a): the baked packages staged, and broken copies of them refused, the choice for the
    # next game, the remembered choice, and the Swift pinned. The copies are made in the scratch folder.
    foreach(suite staging wardrobe preference changing-room)
        add_test(NAME appearance.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite} "${stadium_scratch}")
    endforeach()
    # The skin contract (milestone 4a): SkinTests and the release tests' catalog check, against the Swift's own text.
    foreach(suite roles recipes json validator library)
        add_test(NAME skin.${suite} COMMAND stadium_cast_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." skin-${suite} "${stadium_scratch}")
    endforeach()

    # The presentation the ride needs (milestone 3a), held to the core and to StadiumKit's own tests, and pinned.
    add_executable(stadium_presentation_tests tests/presentation_main.c tests/swift_source.c tests/test_presentation.c tests/test_play.c
        tests/test_billboard.c)
    target_include_directories(stadium_presentation_tests PRIVATE tests)
    target_link_libraries(stadium_presentation_tests PRIVATE stadium_presentation stadium_assets)
    target_compile_options(stadium_presentation_tests PRIVATE ${stadium_warnings})
    target_compile_definitions(stadium_presentation_tests PRIVATE STADIUM_ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
    foreach(suite cameras rig cart mascots session pins turf footprints assists menus captions views touches sources billboard)
        add_test(NAME presentation.${suite} COMMAND stadium_presentation_tests "${CMAKE_CURRENT_SOURCE_DIR}/.." ${suite})
    endforeach()
    if(STADIUM_RAYLIB OR STADIUM_PREVIEW)
        # The committed assets as raylib's glTF parser reads them.
        add_executable(stadium_gltf_check tests/check_gltf.c)
        target_include_directories(stadium_gltf_check PRIVATE "${raylib_SOURCE_DIR}/src/external")
        target_link_libraries(stadium_gltf_check PRIVATE stadium_core)
        target_compile_options(stadium_gltf_check PRIVATE ${stadium_warnings})
        add_test(NAME assets.cgltf COMMAND stadium_gltf_check "${stadium_field_assets}")
        add_test(NAME assets.cgltf-shapes COMMAND stadium_gltf_check "${stadium_shapes_assets}")
        add_test(NAME assets.cgltf-mascots COMMAND stadium_gltf_check "${stadium_mascots_assets}")
    endif()
    if(STADIUM_PREVIEW AND STADIUM_BUILD_TOOLS)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/preview" "${CMAKE_CURRENT_BINARY_DIR}/preview-shapes")
        add_test(NAME assets.preview COMMAND stadium-preview "${stadium_field_assets}" "${CMAKE_CURRENT_BINARY_DIR}/preview")
        add_test(NAME assets.preview-shapes COMMAND stadium-preview "${stadium_shapes_assets}" "${CMAKE_CURRENT_BINARY_DIR}/preview-shapes")
    endif()
    if(STADIUM_FRONTEND AND STADIUM_BUILD_TOOLS AND PLATFORM STREQUAL "Memory")
        add_executable(stadium_music_tests tests/test_music.c)
        target_link_libraries(stadium_music_tests PRIVATE stadium_frontend)
        target_compile_options(stadium_music_tests PRIVATE ${stadium_warnings})
        add_test(NAME frontend.music COMMAND stadium_music_tests)
        add_executable(stadium_stands_tests tests/test_stands.c)
        target_link_libraries(stadium_stands_tests PRIVATE stadium_frontend)
        target_compile_options(stadium_stands_tests PRIVATE ${stadium_warnings})
        add_test(NAME frontend.stands COMMAND stadium_stands_tests)
        # The headless job builds the frame tool explicitly before running the frontend tests.
        add_dependencies(stadium-frames stadium_stands_tests)
        # The golden frames, and whale-clooney's loop run headless for a few seconds of play.
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/frames")
        foreach(package field shapes)
            add_test(NAME frontend.frames-${package}
                COMMAND stadium-frames "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" "${CMAKE_CURRENT_BINARY_DIR}/frames" --package ${package}
                        --check "${CMAKE_CURRENT_SOURCE_DIR}/tests/frames")
        endforeach()
        add_test(NAME frontend.budget COMMAND stadium-frames "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" "${CMAKE_CURRENT_BINARY_DIR}/frames" --audit)
        # A switch of package at a new game (milestone 6a): the ride starts on Field, chooses Shapes for the next game
        # and plays again, and the package it loads draws every one of Shapes' golden frames.
        add_test(NAME frontend.frames-switch COMMAND stadium-frames "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" "${CMAKE_CURRENT_BINARY_DIR}/frames-switch"
                 --from field --package shapes --check "${CMAKE_CURRENT_SOURCE_DIR}/tests/frames")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/frames-switch")
        # The recovery screen, when neither the chosen package nor Field passes (here, an empty folder of packages).
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/no-packages")
        add_test(NAME frontend.recovery COMMAND stadium-frames "${CMAKE_CURRENT_BINARY_DIR}/no-packages" "${CMAKE_CURRENT_BINARY_DIR}/frames"
                 --recovery --package shapes --check "${CMAKE_CURRENT_SOURCE_DIR}/tests/frames")
        # With the sound off: a test plays nothing aloud, and opens no device; and it neither reads nor writes the
        # remembered choice of appearance. Xcode adds the last two when it starts the app.
        add_test(NAME frontend.play COMMAND whale-clooney --assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" --frames 240 --sound off --preferences none
                 -NSDocumentRevisionsDebugMode YES)
        # From the billboard to the desks and back, by the mouse and by a key.
        if(TARGET ada)
            add_executable(stadium_desks_test tests/test_desks.c tools/desks.c)
            target_include_directories(stadium_desks_test PRIVATE tools)
            target_link_libraries(stadium_desks_test PRIVATE stadium_frontend ada)
            target_compile_options(stadium_desks_test PRIVATE ${stadium_warnings})
            target_compile_definitions(stadium_desks_test PRIVATE STADIUM_DESKS)
            add_test(NAME frontend.desks COMMAND stadium_desks_test "${CMAKE_CURRENT_SOURCE_DIR}/../Assets")
            add_test(NAME frontend.desks-wide COMMAND stadium_desks_test "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" --wide)
            set_tests_properties(frontend.desks frontend.desks-wide PROPERTIES ENVIRONMENT "WHALEY_LOG=none")
            add_dependencies(stadium-frames stadium_desks_test)
        endif()
        # With no package that passes, the recovery screen shows and the ride never starts.
        add_test(NAME frontend.play-recovery COMMAND whale-clooney --assets "${CMAKE_CURRENT_BINARY_DIR}/no-packages" --frames 30 --sound off --preferences none)
        set_tests_properties(frontend.play-recovery PROPERTIES PASS_REGULAR_EXPRESSION "30 frames, tick 0, no package \\(the recovery screen for 30 frames\\), silent")
        # A package that passes its checks but whose art does not load falls back to Field, and with Field's unloadable
        # too stops at the recovery screen (a copy of the packages in the scratch folder).
        add_test(NAME frontend.play-unloadable COMMAND ${CMAKE_COMMAND} -DPLAY=$<TARGET_FILE:whale-clooney> "-DASSETS=${CMAKE_CURRENT_SOURCE_DIR}/../Assets"
                 "-DSCRATCH=${stadium_scratch}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/unloadable.cmake")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            # The sound on a device that plays nothing aloud: ALSA's null device (no PulseAudio server to reach), so the
            # stream, its callback and the lock run beside the game's ticks and close cleanly. Where ALSA is missing the
            # ride runs silent and the test still passes.
            file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/alsa")
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/alsa/.asoundrc" "pcm.!default { type null }\n")
            add_test(NAME frontend.play-sound COMMAND whale-clooney --assets "${CMAKE_CURRENT_SOURCE_DIR}/../Assets" --frames 60 --sound speakers
                     --preferences none)
            set_tests_properties(frontend.play-sound PROPERTIES TIMEOUT 600 PASS_REGULAR_EXPRESSION "60 frames, tick 60, field, (with sound|silent)"
                ENVIRONMENT "HOME=${CMAKE_CURRENT_BINARY_DIR}/alsa;PULSE_SERVER=unix:${CMAKE_CURRENT_BINARY_DIR}/alsa/no-server")
        endif()
    endif()
    if(STADIUM_BUILD_TOOLS)
        add_test(NAME commands.bake
            COMMAND stadium-bake --check --tolerance ${stadium_bake_tolerance} "${stadium_field_package}" "${stadium_field_assets}")
        add_test(NAME commands.bake-shapes
            COMMAND stadium-bake --check --tolerance ${stadium_bake_tolerance} "${stadium_shapes_package}" "${stadium_shapes_assets}")
        add_test(NAME commands.bake-mascots
            COMMAND stadium-bake --check --tolerance ${stadium_bake_tolerance} --mascots "${stadium_mascots_assets}")
        add_test(NAME commands.skin COMMAND stadium-skin --budget phone "${stadium_field_package}" "${stadium_shapes_package}")
        set_tests_properties(commands.skin PROPERTIES PASS_REGULAR_EXPRESSION "field r3 \\(Field\\): resolved, as pinned.*shapes r1 \\(Shapes\\): resolved, as pinned")
        add_test(NAME commands.skin-refuses COMMAND stadium-skin "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        set_tests_properties(commands.skin-refuses PROPERTIES WILL_FAIL TRUE)
        add_test(NAME commands.bake-refuses
            COMMAND ${CMAKE_COMMAND} -DBAKE=$<TARGET_FILE:stadium-bake> -DPACKAGE=${stadium_field_package} -DASSETS=${stadium_field_assets}
                    -DSCRATCH=${stadium_scratch} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/bake_refuses.cmake)
        add_test(NAME commands.controls
            COMMAND ${CMAKE_COMMAND} -DSTADIUM=$<TARGET_FILE:stadium> -DWHALEKART=$<TARGET_FILE:whalekart> -DTESTS=${stadium_fixtures}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_controls.cmake)
    endif()
endif()
