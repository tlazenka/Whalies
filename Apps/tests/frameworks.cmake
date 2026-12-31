# The apps link what the Objective-C in Apps/UIKit imports, and what miniaudio calls in raudio_uikit.m. Xcode doesn't see to that by itself here
# (RaylibUIKit.xcconfig), and without a Mac nobody would notice.
#
#   cmake -P Apps/tests/frameworks.cmake

get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
file(STRINGS "${root}/RaylibUIKit.xcconfig" linked REGEX "^OTHER_LDFLAGS")
file(GLOB sources RELATIVE "${root}" "${root}/Apps/UIKit/*.h" "${root}/Apps/UIKit/*.m")
set(imported 0)
foreach(source IN LISTS sources)
    file(STRINGS "${root}/${source}" imports REGEX "^#import <[A-Za-z]+/")
    foreach(line IN LISTS imports)
        string(REGEX REPLACE "^#import <([A-Za-z]+)/.*" "\\1" framework "${line}")
        math(EXPR imported "${imported} + 1")
        if(NOT "${linked} " MATCHES "-framework ${framework} ")
            string(APPEND missing "\n${source} imports ${framework}")
        endif()
    endforeach()
endforeach()
# On a Mac miniaudio looks for these functions when it runs. For an iPhone and for Catalyst it has them linked, and so its documentation asks for this.
file(STRINGS "${root}/Vendor/raylib/src/external/miniaudio.h" calls REGEX "= \\(ma_proc\\)CF[A-Z]")
if(NOT calls)
    message(FATAL_ERROR "miniaudio.h doesn't call CoreFoundation any more. This looks for the wrong thing.")
elseif(NOT "${linked} " MATCHES "-framework CoreFoundation ")
    string(APPEND missing "\nVendor/raylib/src/external/miniaudio.h calls CoreFoundation")
endif()
if(missing)
    message(FATAL_ERROR "RaylibUIKit.xcconfig doesn't link this:${missing}")
elseif(NOT imported)
    message(FATAL_ERROR "Nothing is imported in Apps/UIKit. This looks in the wrong place.")
endif()
message(STATUS "${imported} imports, and all are linked")
