# Module index: the table of framework modules in README.md, between
#   <!-- modules:begin --> and <!-- modules:end -->
# One row per directory in framework/, with the first sentence of the module's
# README.md (its first line of text), so the description lives next to the code
# and the table follows it.
#
# Run as a script to update README.md from the working tree:
#   cmake -P tools/docs/module_index.cmake
# or include it and call muse_docs_update_module_index(<framework root> <source> <var>),
# where <source> is WORKTREE or INDEX (the staged files, for a commit hook).

set(MUSE_DOCS_MODULES_BEGIN "<!-- modules:begin -->")
set(MUSE_DOCS_MODULES_END "<!-- modules:end -->")

# Sets out_var to the first sentence of text; "e.g." does not end a sentence
function(_muse_docs_first_sentence text out_var)
    set(rest "${text}")
    set(head "")
    # A variable, not while(TRUE): without cmake_minimum_required, CMake < 4
    # reads TRUE in while() as a variable name (policy CMP0012)
    set(more ON)
    while(more)
        string(FIND "${rest}" ". " pos)
        if(pos EQUAL -1)
            set(${out_var} "${head}${rest}" PARENT_SCOPE)
            return()
        endif()
        math(EXPR after "${pos} + 2")
        string(SUBSTRING "${rest}" 0 ${pos} before)
        string(SUBSTRING "${rest}" ${after} 1 next)
        if(NOT before MATCHES "(^|[ (])e\\.g$" AND next MATCHES "[A-Z]")
            set(${out_var} "${head}${before}." PARENT_SCOPE)
            return()
        endif()
        string(SUBSTRING "${rest}" 0 ${after} part)
        string(APPEND head "${part}")
        string(SUBSTRING "${rest}" ${after} -1 rest)
    endwhile()
endfunction()

# Sets out_var to the description of a module from its README text: the first
# sentence of the first line that is text (not a heading, image, quote, table,
# comment or code fence). Lines are split by hand, not as a CMake list, so that
# ";" and "[" in the text stay as they are.
function(_muse_docs_description text out_var)
    set(${out_var} "" PARENT_SCOPE)
    string(REPLACE "\r" "" rest "${text}")
    string(APPEND rest "\n")
    set(more ON)
    while(more)
        string(FIND "${rest}" "\n" pos)
        if(pos EQUAL -1)
            return()
        endif()
        string(SUBSTRING "${rest}" 0 ${pos} line)
        math(EXPR after "${pos} + 1")
        string(SUBSTRING "${rest}" ${after} -1 rest)
        string(STRIP "${line}" line)
        if(line STREQUAL "" OR line MATCHES "^(#|!|>|\\||<!--|\\[!|```)")
            continue()
        endif()
        _muse_docs_first_sentence("${line}" desc)
        string(REPLACE "|" "\\|" desc "${desc}")
        set(${out_var} "${desc}" PARENT_SCOPE)
        return()
    endwhile()
endfunction()

function(_muse_docs_git mf_root out_var)
    execute_process(
        COMMAND git -C "${mf_root}" -c core.quotepath=off ${ARGN}
        RESULT_VARIABLE git_result
        OUTPUT_VARIABLE git_output
        ERROR_VARIABLE git_error
    )
    if(NOT git_result EQUAL 0)
        message(FATAL_ERROR "module index: git ${ARGN} failed: ${git_error}")
    endif()
    set(${out_var} "${git_output}" PARENT_SCOPE)
endfunction()

# Sets out_var to the generated table, from the working tree or the index
function(muse_docs_module_table mf_root source out_var)
    set(modules "")
    if(source STREQUAL "INDEX")
        _muse_docs_git("${mf_root}" files ls-files -- framework/)
        string(REGEX MATCHALL "framework/[^/\n]+/" dirs "${files}")
        foreach(dir ${dirs})
            string(REGEX REPLACE "^framework/([^/]+)/$" "\\1" name "${dir}")
            list(APPEND modules "${name}")
        endforeach()
        list(REMOVE_DUPLICATES modules)
        set(files "\n${files}")
    else()
        file(GLOB entries RELATIVE "${mf_root}/framework" "${mf_root}/framework/*")
        foreach(name ${entries})
            if(IS_DIRECTORY "${mf_root}/framework/${name}")
                list(APPEND modules "${name}")
            endif()
        endforeach()
    endif()
    list(SORT modules)

    set(table "| Module | Description |\n|---|---|\n")
    foreach(name ${modules})
        set(readme "framework/${name}/README.md")
        set(text "")
        set(has_readme FALSE)
        if(source STREQUAL "INDEX")
            string(FIND "${files}" "\n${readme}\n" pos)
            if(NOT pos EQUAL -1)
                set(has_readme TRUE)
                _muse_docs_git("${mf_root}" text show ":${readme}")
            endif()
        elseif(EXISTS "${mf_root}/${readme}")
            set(has_readme TRUE)
            file(READ "${mf_root}/${readme}" text)
        endif()
        if(has_readme)
            _muse_docs_description("${text}" desc)
            if(desc STREQUAL "")
                set(desc "_no description yet_")
            endif()
            string(APPEND table "| [${name}](${readme}) | ${desc} |\n")
        else()
            string(APPEND table "| [${name}](framework/${name}/) | _no README yet_ |\n")
        endif()
    endforeach()
    set(${out_var} "${table}" PARENT_SCOPE)
endfunction()

# Rewrites the table in <mf_root>/README.md; sets changed_var to TRUE if the
# file changed
function(muse_docs_update_module_index mf_root source changed_var)
    set(${changed_var} FALSE PARENT_SCOPE)
    set(readme "${mf_root}/README.md")
    if(NOT EXISTS "${readme}")
        return()
    endif()
    file(READ "${readme}" text)
    string(FIND "${text}" "${MUSE_DOCS_MODULES_BEGIN}" begin)
    string(FIND "${text}" "${MUSE_DOCS_MODULES_END}" end)
    if(begin EQUAL -1 OR end EQUAL -1 OR end LESS begin)
        message(FATAL_ERROR "module index: ${readme} has no ${MUSE_DOCS_MODULES_BEGIN} ... ${MUSE_DOCS_MODULES_END} block")
    endif()
    string(LENGTH "${MUSE_DOCS_MODULES_BEGIN}" begin_len)
    math(EXPR head_len "${begin} + ${begin_len}")
    string(SUBSTRING "${text}" 0 ${head_len} head)
    string(SUBSTRING "${text}" ${end} -1 tail)
    muse_docs_module_table("${mf_root}" "${source}" table)
    set(new_text "${head}\n${table}${tail}")
    if(NOT new_text STREQUAL text)
        file(WRITE "${readme}" "${new_text}")
        set(${changed_var} TRUE PARENT_SCOPE)
    endif()
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    get_filename_component(_mf_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
    muse_docs_update_module_index("${_mf_root}" WORKTREE _changed)
    if(_changed)
        message(STATUS "module index: README.md updated")
    endif()
endif()
