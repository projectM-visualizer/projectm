# Helpers to give the global symbols of vendored C libraries (glad, stb_image) a projectM-specific prefix.
#
# libprojectM builds these libraries into its own binary. Their symbols are hidden in shared builds, but a
# static libprojectM exports them, so an application that links it and also uses its own copy of glad or
# stb_image would get duplicate or mismatched symbols. Instead of editing the vendored code, a generated
# header "#define"s each global symbol to a prefixed name, and it is force-included into every translation
# unit that defines or uses these symbols. See issue #1038.
#
# The header is written at build time by a custom command (see GenerateVendoredSymbolHeader.cmake), which
# only runs if the header doesn't exist yet or one of the files it is generated from has changed.

set(PROJECTM_VENDORED_SYMBOL_PREFIX "projectM_")
set(_PROJECTM_VENDORED_SYMBOLS_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/GenerateVendoredSymbolHeader.cmake")

# Adds an INTERFACE library that force-includes a generated symbol prefix header.
#
#   projectm_add_vendored_symbol_header(<target>
#       LIBRARY <library name>
#       HEADER <output header path>
#       DECLARATION_MACRO <macro>
#       SCAN_FILES <header>...
#       [SYMBOLS <symbol>...]
#       )
#
# The symbol names are read from the lines of the SCAN_FILES that start with DECLARATION_MACRO, e.g.
# "GLAD_API_CALL" or "STBIDEF": for each line, the name in front of the first "(" (functions), or else the last
# name on the line (variables). SYMBOLS adds names that aren't declared with the macro.
#
# Link <target> to every target that defines or uses the symbols. It adds the compile option, and it makes
# sure the header is generated before these targets are compiled.
function(projectm_add_vendored_symbol_header target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "LIBRARY;HEADER;DECLARATION_MACRO" "SCAN_FILES;SYMBOLS")

    # The lists are passed to the script with "|" as the separator, as ";" would split the arguments.
    string(JOIN "|" _scan_files ${ARG_SCAN_FILES})
    string(JOIN "|" _symbols ${ARG_SYMBOLS})

    set(_depends ${ARG_SCAN_FILES} "${_PROJECTM_VENDORED_SYMBOLS_SCRIPT}")
    if(ARG_SYMBOLS)
        # The additional symbols are listed in the calling CMakeLists.txt.
        list(APPEND _depends "${CMAKE_CURRENT_LIST_FILE}")
    endif()

    add_custom_command(OUTPUT "${ARG_HEADER}"
            COMMAND "${CMAKE_COMMAND}"
            "-DOUTPUT=${ARG_HEADER}"
            "-DLIBRARY=${ARG_LIBRARY}"
            "-DPREFIX=${PROJECTM_VENDORED_SYMBOL_PREFIX}"
            "-DDECLARATION_MACRO=${ARG_DECLARATION_MACRO}"
            "-DSCAN_FILES=${_scan_files}"
            "-DSYMBOLS=${_symbols}"
            -P "${_PROJECTM_VENDORED_SYMBOLS_SCRIPT}"
            DEPENDS ${_depends}
            COMMENT "Generating the ${ARG_LIBRARY} symbol prefix header"
            VERBATIM
            )
    add_custom_target(${target}_generate DEPENDS "${ARG_HEADER}")

    add_library(${target} INTERFACE)
    if(MSVC)
        target_compile_options(${target} INTERFACE "/FI${ARG_HEADER}")
    else()
        target_compile_options(${target} INTERFACE "SHELL:-include \"${ARG_HEADER}\"")
    endif()
    # Dependencies of an INTERFACE library are added to every target linking it, so these targets are only
    # compiled after the header was generated.
    add_dependencies(${target} ${target}_generate)
endfunction()
