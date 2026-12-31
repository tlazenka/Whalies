# raylib 6.2 for all games in C and Objective-C, vendored in Vendor/raylib and checked at configure time.
#
# Vendor/raylib holds the tag's src/ folder whole and the build files raylib's CMake reads, unchanged, and nothing is
# downloaded. Before any of raylib's CMake runs, every file there must match its record, Vendor/raylib/UPSTREAM.sha256,
# and the src/ folder must hash to the digest pinned below, which the tag's own src/ gave when it was pinned. An edited,
# missing or added file stops the configure step. (.DS_Store files, which Finder writes, are passed over.)
#
#   include(cmake/raylib.cmake)    stadium_raylib(<build raylib: ON or OFF>) sets raylib_SOURCE_DIR, raylib_BINARY_DIR
#   -DSTADIUM_RAYLIB_DIR=<dir>     builds another copy instead, to try another version: unchecked, with a warning
#
# From Whale-Clooney/Engine, given a clean clone of a tag (git clone --depth 1 --branch TAG https://github.com/raysan5/raylib):
#   cmake -DRAYLIB_SOURCE_DIR=<clone> -P cmake/raylib.cmake               prints the digest of its src/, to pin
#   cmake -DRAYLIB_SOURCE_DIR=<clone> -DVENDOR=ON -P cmake/raylib.cmake   vendors it: Vendor/raylib's files become the
#                                                                         clone's, with their record

set(stadium_raylib_tag 6.2)
# The commit tag 6.2 named when it was pinned, for the record, and the SHA-256 of its src/ folder: every file's
# SHA-256 and path relative to src/, one "<sha256>  <path>" line each, sorted by path.
set(stadium_raylib_commit 02566453880e06bec97f5b8160fa6fe1e98397ca)
set(stadium_raylib_src_sha256 26794cf37fef3b0854e02880c8b5d8784b548b72c2a7a8b829b7da3ab2a96400)
# What is vendored of a raylib tree: its src/ folder whole, and the files its CMake reads (README.md and LICENSE are
# its packaging's description and licence).
set(stadium_raylib_kept src cmake CMakeLists.txt CMakeOptions.txt raylib.pc.in LICENSE README.md)
get_filename_component(stadium_raylib_dir "${CMAKE_CURRENT_LIST_DIR}/../../../Vendor/raylib" ABSOLUTE)

# Every file under dir, relative to it and sorted by path: all but .DS_Store files and, at the top, the vendored
# folder's record.
function(stadium_raylib_files dir out)
    file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    list(FILTER files EXCLUDE REGEX "(^|/)\\.DS_Store$")
    list(REMOVE_ITEM files UPSTREAM.sha256)
    list(SORT files)
    set(${out} "${files}" PARENT_SCOPE)
endfunction()

# One "<sha256>  <path>" line for each file, in the list's order.
function(stadium_raylib_manifest dir files out)
    set(manifest "")
    foreach(f IN LISTS files)
        file(SHA256 "${dir}/${f}" h)
        string(APPEND manifest "${h}  ${f}\n")
    endforeach()
    set(${out} "${manifest}" PARENT_SCOPE)
endfunction()

# The digest of a raylib tree's src/ folder, and in <out>_COUNT how many files it covers.
function(stadium_raylib_digest dir out)
    stadium_raylib_files("${dir}/src" files)
    stadium_raylib_manifest("${dir}/src" "${files}" manifest)
    string(SHA256 digest "${manifest}")
    list(LENGTH files count)
    set(${out} "${digest}" PARENT_SCOPE)
    set(${out}_COUNT "${count}" PARENT_SCOPE)
endfunction()

# The vendored folder against its record. A difference stops the configure step, naming each file that differs.
function(stadium_raylib_check_record dir)
    if(NOT EXISTS "${dir}/UPSTREAM.sha256")
        message(FATAL_ERROR "${dir}/UPSTREAM.sha256 is missing: the vendored raylib has no record to check it against.")
    endif()
    stadium_raylib_files("${dir}" files)
    stadium_raylib_manifest("${dir}" "${files}" manifest)
    string(REGEX MATCHALL "[^\n]+" found "${manifest}")
    file(READ "${dir}/UPSTREAM.sha256" record)
    string(REGEX MATCHALL "[^\n]+" lines "${record}")
    if(found STREQUAL lines)
        return()
    endif()
    set(listed "")
    set(changed "")
    set(missing "")
    foreach(line IN LISTS lines)
        if(NOT line MATCHES "^([0-9a-f]+)  (.+)$")
            message(FATAL_ERROR "${dir}/UPSTREAM.sha256 has a line that is not \"<sha256>  <path>\": ${line}")
        endif()
        set(h "${CMAKE_MATCH_1}")
        set(f "${CMAKE_MATCH_2}")
        list(APPEND listed "${f}")
        if(NOT EXISTS "${dir}/${f}")
            list(APPEND missing "${f}")
        else()
            file(SHA256 "${dir}/${f}" now)
            if(NOT now STREQUAL h)
                list(APPEND changed "${f}")
            endif()
        endif()
    endforeach()
    set(added "${files}")
    if(listed)
        list(REMOVE_ITEM added ${listed})
    endif()
    set(report "")
    foreach(kind changed missing added)
        if(${kind})
            list(JOIN ${kind} ", " names)
            string(APPEND report "\n  ${kind}: ${names}")
        endif()
    endforeach()
    if(report STREQUAL "")
        set(report "\n  the record's lines are out of order or repeated")
    endif()
    message(FATAL_ERROR "The vendored raylib in ${dir} differs from its record, UPSTREAM.sha256:${report}\n"
                        "Restore the folder with git (git checkout -- <folder>, and delete what was added). A "
                        "deliberate change is listed in hub.toml, and recorded in UPSTREAM.sha256 and the pin "
                        "in cmake/raylib.cmake together.")
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    if(NOT RAYLIB_SOURCE_DIR)
        message(FATAL_ERROR "Usage: cmake -DRAYLIB_SOURCE_DIR=<raylib clone> [-DVENDOR=ON] -P cmake/raylib.cmake")
    endif()
    get_filename_component(source "${RAYLIB_SOURCE_DIR}" ABSOLUTE)
    stadium_raylib_digest("${source}" digest)
    message("${digest} (${digest_COUNT} files under ${source}/src)")
    if(VENDOR)
        foreach(part IN LISTS stadium_raylib_kept)
            if(NOT EXISTS "${source}/${part}")
                message(FATAL_ERROR "${source} has no ${part}: vendor a raylib tree, a clean clone of its tag.")
            endif()
        endforeach()
        # What was vendored goes, and the clone's files come in.
        file(GLOB old LIST_DIRECTORIES true "${stadium_raylib_dir}/*")
        if(old)
            file(REMOVE_RECURSE ${old})
        endif()
        file(MAKE_DIRECTORY "${stadium_raylib_dir}")
        foreach(part IN LISTS stadium_raylib_kept)
            file(COPY "${source}/${part}" DESTINATION "${stadium_raylib_dir}")
        endforeach()
        stadium_raylib_files("${stadium_raylib_dir}" files)
        stadium_raylib_manifest("${stadium_raylib_dir}" "${files}" manifest)
        file(WRITE "${stadium_raylib_dir}/UPSTREAM.sha256" "${manifest}")
        list(LENGTH files count)
        message("Vendored ${count} files into ${stadium_raylib_dir}, and wrote their record. Pin the tag, its commit "
                "and the digest above in cmake/raylib.cmake, and the tag in hub.toml.")
    endif()
    return()
endif()

set(STADIUM_RAYLIB_DIR "" CACHE PATH
    "Another copy of raylib to build instead of the vendored ${stadium_raylib_tag}, to try another version (unchecked)")

macro(stadium_raylib build)
    if(STADIUM_RAYLIB_DIR)
        get_filename_component(raylib_SOURCE_DIR "${STADIUM_RAYLIB_DIR}" ABSOLUTE)
        if(NOT EXISTS "${raylib_SOURCE_DIR}/src/raylib.h")
            message(FATAL_ERROR "STADIUM_RAYLIB_DIR is ${raylib_SOURCE_DIR}, which has no src/raylib.h.")
        endif()
        stadium_raylib_digest("${raylib_SOURCE_DIR}" stadium_raylib_found)
        if(stadium_raylib_found STREQUAL stadium_raylib_src_sha256)
            message(STATUS "raylib ${stadium_raylib_tag}: ${raylib_SOURCE_DIR} (STADIUM_RAYLIB_DIR), src/ as pinned")
        else()
            message(WARNING "raylib from ${raylib_SOURCE_DIR} (STADIUM_RAYLIB_DIR), not the vendored "
                            "${stadium_raylib_tag}: its src/ hashes to ${stadium_raylib_found}, not "
                            "${stadium_raylib_src_sha256}. The golden frames and the checks expect "
                            "${stadium_raylib_tag}.")
        endif()
    else()
        set(raylib_SOURCE_DIR "${stadium_raylib_dir}")
        stadium_raylib_check_record("${raylib_SOURCE_DIR}")
        stadium_raylib_digest("${raylib_SOURCE_DIR}" stadium_raylib_found)
        if(NOT stadium_raylib_found STREQUAL stadium_raylib_src_sha256)
            message(FATAL_ERROR "The vendored raylib's src/ hashes to ${stadium_raylib_found}, not the pinned "
                                "${stadium_raylib_src_sha256}, though every file matches UPSTREAM.sha256: the record "
                                "was changed without the pin. Restore Vendor/raylib with git, or vendor a tag as the "
                                "top of cmake/raylib.cmake says.")
        endif()
        message(STATUS "raylib ${stadium_raylib_tag}: vendored in ${raylib_SOURCE_DIR}, as recorded and pinned "
                       "(${stadium_raylib_found_COUNT} files in src/)")
    endif()
    set(raylib_BINARY_DIR "${CMAKE_BINARY_DIR}/raylib")
    if(${build})
        # raylib's own build, only for what links it. Its platform is chosen per build folder: Memory, the software
        # renderer with a memory framebuffer, needs no window, GPU or X11 (the previews and golden frames); Desktop
        # (GLFW) and Web (Emscripten, the default under emcmake) are for whale-clooney. UIKit is what Xcode builds the apps for
        # iPhone, iPad and Mac Catalyst with. Here it has a host and a GPU for tests: Apps/CMakeLists.txt.
        if(EMSCRIPTEN)
            set(PLATFORM Web CACHE STRING "raylib platform: Memory, Desktop, Web or UIKit")
        else()
            set(PLATFORM Memory CACHE STRING "raylib platform: Memory, Desktop, Web or UIKit")
        endif()
        set(BUILD_EXAMPLES OFF CACHE BOOL "Build the raylib examples")
        if(PLATFORM STREQUAL "UIKit")
            add_subdirectory("${stadium_raylib_dir}/../../Apps" "${raylib_BINARY_DIR}" EXCLUDE_FROM_ALL)
        else()
            add_subdirectory("${raylib_SOURCE_DIR}" "${raylib_BINARY_DIR}" EXCLUDE_FROM_ALL)
        endif()
        # The picture on Countee Cullen's desktop is a JPEG, which raylib reads only if it is asked to.
        target_compile_definitions(raylib PRIVATE SUPPORT_FILEFORMAT_JPG=1)
        if(EMSCRIPTEN)
            # The browser and audio backends use EM_ASM, which requires the GNU C dialect.
            set_property(TARGET raylib PROPERTY C_EXTENSIONS ON)
        endif()
    endif()
endmacro()
