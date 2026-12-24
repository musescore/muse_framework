# C++ code style helpers for the hook handlers (included by dispatch.cmake).
#
# The framework's code style (uncrustify, tools/codestyle/uncrustify_muse.cfg)
# applies to .h/.hpp/.cpp/.mm files in the framework's tree and, in a consumer, in its
# src/: the consumers' CI checks src/ with the framework's config. Other files
# (other submodules such as muse_deps, Audacity's au3/, files outside the
# project) and files under a directory marked with .untidy are left alone, as
# in format_dir.cmake.

# Sets out_var to TRUE if the code style applies to file_path (an absolute,
# real path) in the repository whose top level is top: all of a framework
# checkout (it has tools/codestyle/uncrustify_muse.cfg), or src/ of a consumer.
# Worked out from the repository, not from the Claude Code project directory,
# so that worktrees and the muse/ submodule are covered as well.
function(muse_cpp_style_applies file_path top out_var)
    set(${out_var} FALSE PARENT_SCOPE)

    get_filename_component(file_ext "${file_path}" LAST_EXT)
    string(TOLOWER "${file_ext}" file_ext)
    if(NOT file_ext MATCHES "^\\.(h|hpp|cpp|mm)$")
        return()
    endif()

    if(EXISTS "${top}/tools/codestyle/uncrustify_muse.cfg")
        set(styled_roots "${top}")
    else()
        set(styled_roots "${top}/src")
    endif()
    set(cmp_file "${file_path}")
    if(WIN32)
        string(TOLOWER "${cmp_file}" cmp_file)
    endif()
    set(style_root "")
    foreach(root ${styled_roots})
        set(cmp_root "${root}")
        if(WIN32)
            string(TOLOWER "${cmp_root}" cmp_root)
        endif()
        cmake_path(IS_PREFIX cmp_root "${cmp_file}" NORMALIZE is_under)
        if(is_under)
            set(style_root "${root}")
            break()
        endif()
    endforeach()
    if(NOT style_root)
        return()
    endif()

    cmake_path(GET file_path PARENT_PATH dir)
    # A variable, not while(TRUE): without cmake_minimum_required, CMake < 4
    # reads TRUE in while() as a variable name (policy CMP0012)
    set(more ON)
    while(more)
        if(EXISTS "${dir}/.untidy")
            return()
        endif()
        if(dir STREQUAL style_root)
            break()
        endif()
        cmake_path(GET dir PARENT_PATH parent)
        if(parent STREQUAL dir)
            break()
        endif()
        set(dir "${parent}")
    endwhile()

    set(${out_var} TRUE PARENT_SCOPE)
endfunction()

# Formats file_path in place with tools/codestyle/format_file.cmake; sets
# changed_var to TRUE if the file changed. Fails loudly if formatting fails.
function(muse_cpp_format file_path changed_var)
    file(SHA256 "${file_path}" hash_before)
    # Run from the framework root: format_file.cmake fetches uncrustify into
    # ./_deps, which the framework's .gitignore covers
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -P "${MF_ROOT}/tools/codestyle/format_file.cmake" "${file_path}"
        WORKING_DIRECTORY "${MF_ROOT}"
        RESULT_VARIABLE format_result
        OUTPUT_VARIABLE format_output
        ERROR_VARIABLE format_output
    )
    if(NOT format_result EQUAL 0)
        message(FATAL_ERROR
            "muse hooks: formatting ${file_path} failed (${format_result}). "
            "Is uncrustify available from muse_deps? Output:\n${format_output}")
    endif()
    file(SHA256 "${file_path}" hash_after)
    if(hash_before STREQUAL hash_after)
        set(${changed_var} FALSE PARENT_SCOPE)
    else()
        set(${changed_var} TRUE PARENT_SCOPE)
    endif()
endfunction()
