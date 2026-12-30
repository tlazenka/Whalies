# ada_embed(FILE NAME [MORE...]) makes NAME.h, in ${ada_made}, of a file under Ada, and appends it to ada_headers. MORE is what
# else it is made of. embed.sh does it, and says what is in the header.
set(ada_made "${CMAKE_CURRENT_BINARY_DIR}/made")
set(ada_dir "${CMAKE_CURRENT_LIST_DIR}")
set(ada_headers "")
file(MAKE_DIRECTORY "${ada_made}")
macro(ada_embed file name)
    add_custom_command(OUTPUT "${ada_made}/${name}.h"
        COMMAND sh "${ada_dir}/embed.sh" "${ada_dir}/${file}" "${ada_made}/${name}.h"
        DEPENDS "${ada_dir}/${file}" "${ada_dir}/embed.sh" ${ARGN} VERBATIM)
    list(APPEND ada_headers "${ada_made}/${name}.h")
endmacro()
