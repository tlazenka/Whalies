# stadium-bake stages a package as the app does before baking it (milestone 4a): a copy of a bundled package whose
# manifest has a key the manifest may not have is refused with the validator's issue, before anything is baked.
#
#   cmake -DBAKE=<stadium-bake> -DPACKAGE=<package dir> -DASSETS=<asset dir> -DSCRATCH=<folder> -P bake_refuses.cmake

file(REMOVE_RECURSE "${SCRATCH}/bake-refuses")
file(COPY "${PACKAGE}" DESTINATION "${SCRATCH}/bake-refuses")
get_filename_component(name "${PACKAGE}" NAME)
set(copy "${SCRATCH}/bake-refuses/${name}")
file(READ "${copy}/manifest.json" manifest)
string(REPLACE "\"catalog\":" "\"author\": \"someone\",\n  \"catalog\":" manifest "${manifest}")
file(WRITE "${copy}/manifest.json" "${manifest}")
execute_process(COMMAND "${BAKE}" --check "${copy}" "${ASSETS}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(result EQUAL 0 OR NOT err MATCHES "unsupportedResource\\(\"unknown manifest keys \\[\\\\\"author\\\\\"\\]\"\\)")
    message(FATAL_ERROR "stadium-bake did not refuse a package the app rejects (status ${result}):\n${err}${out}")
endif()
message(STATUS "refused: ${err}")
