# A package that passes its checks but whose art does not load is a failed candidate (milestone 6a): whale-clooney
# falls back to Field and the ride runs, as it does for a choice that fails its checks; with Field's art unloadable
# too, it stops at the recovery screen and the ride never starts.
#
#   cmake -DPLAY=<whale-clooney> -DASSETS=<Whale-Clooney/Assets> -DSCRATCH=<folder> -P unloadable.cmake

set(copy "${SCRATCH}/unloadable-art")

# The packages copied, one package's venue.glb replaced by bytes that are not glTF and its record in assets.json made to
# match them, so that the copy passes staging and fails only to load.
function(break_art package)
    set(folder "${copy}/${package}")
    file(SHA256 "${folder}/venue.glb" before)
    file(SIZE "${folder}/venue.glb" before_size)
    file(WRITE "${folder}/venue.glb" "not a glb")
    file(SHA256 "${folder}/venue.glb" after)
    file(READ "${folder}/assets.json" text)
    set(record "\"bytes\": ${before_size},\n      \"file\": \"venue.glb\",")
    string(FIND "${text}" "${record}" at)
    string(FIND "${text}" "\"sha256\": \"${before}\"" sha_at)
    if(at LESS 0 OR sha_at LESS 0)
        message(FATAL_ERROR "${package}'s assets.json has no record of venue.glb to change")
    endif()
    string(REPLACE "${record}" "\"bytes\": 9,\n      \"file\": \"venue.glb\"," text "${text}")
    string(REPLACE "\"sha256\": \"${before}\"" "\"sha256\": \"${after}\"" text "${text}")
    file(WRITE "${folder}/assets.json" "${text}")
endfunction()

function(play expected what)
    execute_process(COMMAND "${PLAY}" --assets "${copy}" --package shapes --frames 30 --sound off --preferences none
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL 0 OR NOT out MATCHES "${expected}" OR NOT err MATCHES "shapes r1 did not load")
        message(FATAL_ERROR "${what}: whale-clooney (status ${result}) said:\n${out}${err}")
    endif()
    message(STATUS "${what}: ${out}")
endfunction()

file(REMOVE_RECURSE "${copy}")
file(MAKE_DIRECTORY "${copy}")
file(COPY "${ASSETS}/field" "${ASSETS}/shapes" "${ASSETS}/mascots" "${ASSETS}/phone" DESTINATION "${copy}")

break_art(shapes)
play("30 frames, tick 30, field, silent" "Shapes unloadable, Field in its place")

break_art(field)
play("30 frames, tick 0, no package \\(the recovery screen for 30 frames\\), silent" "neither loads, the recovery screen")
file(REMOVE_RECURSE "${copy}")
