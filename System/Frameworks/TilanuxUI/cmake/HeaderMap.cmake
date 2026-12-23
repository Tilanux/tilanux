# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# tilanux_ui_map_headers(<target> STAGING_DIRECTORY <dir>
#     [INSTALL_DESTINATION <dir>] [HEADERS <source> <include path> ...]
#     [INTERNAL_HEADERS <source> <include path> ...])
#
# Decouples where a header lives in the source tree from the path its
# consumers include. Each source header (relative to the calling
# directory) is staged at its include path under the staging directory, as
# a symbolic link so that diagnostics and edits refer to the one source
# file, and the staging directory heads the target's build include path.
# With INSTALL_DESTINATION each of HEADERS is also installed at its include
# path below that destination; INTERNAL_HEADERS are only staged, for the
# library's own sources and in-tree tests. An include path may appear only
# once across both lists, and the staging directory belongs to one call: it
# is rebuilt from the map on every configure.
function(tilanux_ui_map_headers target)
    cmake_parse_arguments(PARSE_ARGV 1 map "" "STAGING_DIRECTORY;INSTALL_DESTINATION" "HEADERS;INTERNAL_HEADERS")
    if(NOT map_STAGING_DIRECTORY OR map_UNPARSED_ARGUMENTS OR NOT (map_HEADERS OR map_INTERNAL_HEADERS))
        message(FATAL_ERROR "tilanux_ui_map_headers: STAGING_DIRECTORY and header pairs are required")
    endif()
    # The staged tree holds exactly the current map: a header dropped from
    # it must stop resolving.
    file(REMOVE_RECURSE ${map_STAGING_DIRECTORY})
    set(mapped)
    foreach(kind HEADERS INTERNAL_HEADERS)
        set(pairs ${map_${kind}})
        list(LENGTH pairs count)
        if(count EQUAL 0)
            continue()
        endif()
        math(EXPR odd "${count} % 2")
        if(odd)
            message(FATAL_ERROR "tilanux_ui_map_headers: ${kind} takes <source> <include path> pairs")
        endif()
        math(EXPR last "${count} - 2")
        foreach(index RANGE 0 ${last} 2)
            math(EXPR next "${index} + 1")
            list(GET pairs ${index} source)
            list(GET pairs ${next} include_path)
            cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
            cmake_path(IS_ABSOLUTE include_path absolute_include)
            if(absolute_include OR include_path MATCHES "(^|/)\\.\\.?(/|$)")
                message(FATAL_ERROR "tilanux_ui_map_headers: ${include_path} is not a relative include path")
            endif()
            if(NOT EXISTS ${source} OR IS_DIRECTORY ${source})
                message(FATAL_ERROR "tilanux_ui_map_headers: ${source} does not exist")
            endif()
            if(include_path IN_LIST mapped)
                message(FATAL_ERROR "tilanux_ui_map_headers: ${include_path} is mapped twice")
            endif()
            list(APPEND mapped ${include_path})
            cmake_path(GET include_path PARENT_PATH directory)
            cmake_path(GET include_path FILENAME name)
            file(MAKE_DIRECTORY ${map_STAGING_DIRECTORY}/${directory})
            file(CREATE_LINK ${source} ${map_STAGING_DIRECTORY}/${include_path} SYMBOLIC)
            if(map_INSTALL_DESTINATION AND kind STREQUAL "HEADERS")
                install(FILES ${source} DESTINATION ${map_INSTALL_DESTINATION}/${directory} RENAME ${name})
            endif()
        endforeach()
    endforeach()
    # Sources that include a mapped header resolve its staged path first.
    target_include_directories(${target} BEFORE PUBLIC $<BUILD_INTERFACE:${map_STAGING_DIRECTORY}>)
endfunction()
