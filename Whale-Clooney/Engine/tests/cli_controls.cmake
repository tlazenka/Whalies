# The commands against the pinned digests: every control recording replayed with `stadium --replay`, the scripted
# scenarios the controls were made from generated again, and the kart demo for both rope models.
#
#   cmake -DSTADIUM=path/to/stadium -DWHALEKART=path/to/whalekart -DTESTS=path/to/Whale-Clooney/Tests
#         -P cli_controls.cmake

cmake_minimum_required(VERSION 3.20)

file(READ "${TESTS}/StadiumGameTests/Fixtures/controls.json" pins)
set(failures 0)

function(expect_digest label want)
    execute_process(COMMAND ${ARGN} OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
    string(REGEX MATCH "digest ([0-9a-f]+)\n$" found "${out}")
    if(NOT rc EQUAL 0 OR NOT CMAKE_MATCH_1 STREQUAL want)
        message(SEND_ERROR "${label}: exit ${rc}, digest '${CMAKE_MATCH_1}', want '${want}' ${err}")
    else()
        message(STATUS "${label}: digest ${want}")
    endif()
endfunction()

function(pin name out)
    string(JSON value GET "${pins}" controls ${name} digest)
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

string(JSON count LENGTH "${pins}" controls)
math(EXPR last "${count} - 1")
foreach(i RANGE ${last})
    string(JSON name MEMBER "${pins}" controls ${i})
    pin(${name} want)
    expect_digest("replay ${name}" ${want} "${STADIUM}" --replay "${TESTS}/StadiumGameTests/Fixtures/Controls/${name}.json")
endforeach()

pin(ride want)
expect_digest("--hand ride" ${want} "${STADIUM}" --hand ride)
foreach(hand right wrong early cancel none)
    pin(hand-${hand} want)
    expect_digest("--hand ${hand}" ${want} "${STADIUM}" --hand ${hand})
endforeach()
pin(fielding want)
expect_digest("--pitcher plate" ${want} "${STADIUM}" --pitcher plate)
pin(pitcher-hold want)
expect_digest("--pitcher hold" ${want} "${STADIUM}" --pitcher hold)
pin(interlude-static want)
expect_digest("--repeat 4 --static --ticks 600" ${want} "${STADIUM}" --repeat 4 --static --ticks 600)

file(READ "${TESTS}/WhaleKartCoreTests/Fixtures/ring-3600.json" ring)
foreach(model a b)
    string(JSON want GET "${ring}" models ${model} digest)
    expect_digest("whalekart --model ${model}" ${want} "${WHALEKART}" --model ${model})
endforeach()
