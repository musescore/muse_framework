# Hook handler, run by dispatch.cmake before a Bash tool call that runs
# `git commit`: formats the C++ files that the commit takes, the same way
# MuseScore Studio's pre-commit hook does for people.
#
# Works in the repositories the command commits in: the one of its working
# directory, and of each `git -C <dir>` and `cd <dir>` in it. Other checkouts
# (the main checkout of a worktree, the muse/ submodule of a consumer when the
# commit is in the consumer) are left alone.
# - Staged files without unstaged changes are formatted and staged again.
# - If the command also stages files (`git add` or `git commit -a`), changed
#   tracked files, and with `git add` also new untracked files, are formatted in
#   place first, since the hook runs before the command.
# - If a staged file needs formatting and also has unstaged changes, the commit
#   is refused: staging the formatted file would also stage those changes.
# - In the framework's own repository, if the commit changes a module README or
#   adds or removes a module, the module table in README.md is updated from the
#   staged files (tools/docs/module_index.cmake) and README.md is staged again,
#   unless it has other unstaged changes.

function(_muse_git out_var)
    execute_process(
        COMMAND git -c core.quotepath=off ${ARGN}
        RESULT_VARIABLE git_result
        OUTPUT_VARIABLE git_output
        ERROR_VARIABLE git_error
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(NOT git_result EQUAL 0)
        message(FATAL_ERROR "muse hooks: git ${ARGN} failed (${git_result}): ${git_error}")
    endif()
    set(${out_var} "${git_output}" PARENT_SCOPE)
endfunction()

# Sets out_var to the repository top level of dir, or "" if dir is not in one
function(_muse_git_toplevel dir out_var)
    set(${out_var} "" PARENT_SCOPE)
    if(NOT IS_DIRECTORY "${dir}")
        return()
    endif()
    execute_process(
        COMMAND git -C "${dir}" rev-parse --show-toplevel
        RESULT_VARIABLE git_result
        OUTPUT_VARIABLE top
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(git_result EQUAL 0 AND top)
        file(REAL_PATH "${top}" top)
        set(${out_var} "${top}" PARENT_SCOPE)
    endif()
endfunction()

# Splits git's newline-separated output into a CMake list
function(_muse_lines text out_var)
    string(REPLACE ";" "\\;" text "${text}")
    string(REPLACE "\n" ";" text "${text}")
    set(${out_var} "${text}" PARENT_SCOPE)
endfunction()

# Sets out_var to the directories named by `git -C <dir>` and `cd <dir>` in the
# command, absolute (relative ones against cwd)
function(_muse_command_dirs command cwd out_var)
    set(ws "[ \t\r\n]")
    set(word "([^ \t\r\n;&|()\"']|\"[^\"]*\"|'[^']*')+")
    string(REGEX MATCHALL "(-C|(^|[;&|(]|${ws})cd)${ws}+${word}" found "${command}")
    set(dirs "")
    foreach(item ${found})
        string(REGEX REPLACE "^.*(-C|cd)${ws}+" "" dir "${item}")
        string(REGEX REPLACE "^[\"'](.*)[\"']$" "\\1" dir "${dir}")
        if(dir STREQUAL "" OR dir MATCHES "^[-~$]")
            continue()
        endif()
        muse_hook_normalize_path(dir)
        cmake_path(ABSOLUTE_PATH dir BASE_DIRECTORY "${cwd}" NORMALIZE)
        list(APPEND dirs "${dir}")
    endforeach()
    set(${out_var} "${dirs}" PARENT_SCOPE)
endfunction()

# Updates the module table in README.md of the framework repository top;
# appends to the restaged/formatted lists of the caller. A plain commit takes
# the table from the index, and only if the staged changes touch a module
# README or the set of modules. A command that stages files itself (git add,
# commit -a) takes it from the working tree, which those files come from.
function(_muse_update_module_table top changed_files stages_files)
    if(stages_files)
        muse_docs_update_module_index("${top}" WORKTREE index_changed)
        _muse_stage_module_table("${top}" "${changed_files}" ${index_changed})
        set(restaged ${restaged} PARENT_SCOPE)
        set(formatted ${formatted} PARENT_SCOPE)
        return()
    endif()
    _muse_git(staged_all -C "${top}" diff --cached --name-only)
    _muse_git(index_dirs -C "${top}" ls-files -- framework/)
    string(REGEX MATCHALL "framework/[^/\n]+/" index_modules "${index_dirs}")
    list(REMOVE_DUPLICATES index_modules)
    set(head_modules "")
    execute_process(
        COMMAND git -C "${top}" rev-parse --verify -q HEAD
        RESULT_VARIABLE has_head OUTPUT_QUIET ERROR_QUIET
    )
    if(has_head EQUAL 0)
        _muse_git(head_dirs -C "${top}" ls-tree -d --name-only HEAD framework/)
        _muse_lines("${head_dirs}" head_list)
        foreach(dir ${head_list})
            list(APPEND head_modules "${dir}/")
        endforeach()
    endif()
    list(SORT index_modules)
    list(SORT head_modules)
    if(NOT staged_all MATCHES "(^|\n)framework/[^/\n]+/README\\.md(\n|$)"
       AND "${index_modules}" STREQUAL "${head_modules}")
        return()
    endif()

    muse_docs_update_module_index("${top}" INDEX index_changed)
    _muse_stage_module_table("${top}" "${changed_files}" ${index_changed})
    set(restaged ${restaged} PARENT_SCOPE)
    set(formatted ${formatted} PARENT_SCOPE)
endfunction()

# Stages README.md after its module table changed, unless it has other
# unstaged changes
macro(_muse_stage_module_table top changed_files index_changed)
    if(${index_changed})
        list(FIND changed_files "README.md" readme_dirty)
        if(readme_dirty EQUAL -1)
            _muse_git(ignored -C "${top}" add -- README.md)
            list(APPEND restaged "${top}/README.md (module table)")
        else()
            list(APPEND formatted "${top}/README.md (module table; it has other unstaged changes, stage it yourself)")
        endif()
    endif()
endmacro()

function(muse_hook_commit_gate command)
    set(ws "[ \t\r\n]")

    # Working directory of the command
    string(JSON cwd ERROR_VARIABLE json_error GET "${HOOK_INPUT}" cwd)
    if(json_error OR cwd STREQUAL "")
        set(cwd "${PROJECT_DIR}")
    endif()
    muse_hook_normalize_path(cwd)

    _muse_command_dirs("${command}" "${cwd}" command_dirs)
    set(tops "")
    foreach(dir "${cwd}" ${command_dirs})
        _muse_git_toplevel("${dir}" top)
        if(top)
            list(APPEND tops "${top}")
        endif()
    endforeach()
    list(REMOVE_DUPLICATES tops)

    # Does the command also stage files before committing?
    set(stages_new FALSE)
    set(stages_changed FALSE)
    if(command MATCHES "${MUSE_GIT}add(${ws}|[;&|)]|$)")
        set(stages_new TRUE)
        set(stages_changed TRUE)
    endif()
    if(command MATCHES "${MUSE_GIT}commit(${ws}+[^;&|]*)?${ws}+(-[b-zA-Z]*a[a-zA-Z]*|--all)(${ws}|[;&|)]|$)")
        set(stages_changed TRUE)
    endif()

    set(restaged "")
    set(formatted "")
    set(blocked "")
    foreach(top ${tops})
        _muse_git(staged -C "${top}" diff --cached --name-only --diff-filter=ACMR)
        _muse_lines("${staged}" staged)
        _muse_git(changed -C "${top}" diff --name-only --diff-filter=ACMR)
        _muse_lines("${changed}" changed)
        set(untracked "")
        if(stages_new)
            _muse_git(untracked -C "${top}" ls-files --others --exclude-standard)
            _muse_lines("${untracked}" untracked)
        endif()

        # Staged files
        foreach(rel ${staged})
            set(abs "${top}/${rel}")
            if(NOT EXISTS "${abs}")
                continue()
            endif()
            file(REAL_PATH "${abs}" abs)
            muse_cpp_style_applies("${abs}" "${top}" applies)
            if(NOT applies)
                continue()
            endif()

            list(FIND changed "${rel}" has_unstaged)
            if(has_unstaged EQUAL -1)
                muse_cpp_format("${abs}" was_changed)
                if(was_changed)
                    _muse_git(ignored -C "${top}" add -- "${rel}")
                    list(APPEND restaged "${abs}")
                endif()
                continue()
            endif()

            # Also has unstaged changes: check a copy of the staged version
            _muse_git(blob -C "${top}" rev-parse ":${rel}")
            get_filename_component(ext "${rel}" LAST_EXT)
            set(tmp_dir "${MF_ROOT}/_deps/muse_hooks")
            file(MAKE_DIRECTORY "${tmp_dir}")
            string(RANDOM LENGTH 12 tmp_id)
            set(tmp "${tmp_dir}/staged-${tmp_id}${ext}")
            execute_process(
                COMMAND git -C "${top}" cat-file blob "${blob}"
                OUTPUT_FILE "${tmp}"
                RESULT_VARIABLE cat_result
            )
            if(NOT cat_result EQUAL 0)
                file(REMOVE "${tmp}")
                message(FATAL_ERROR "muse hooks: cannot read the staged ${rel}")
            endif()
            muse_cpp_format("${tmp}" was_changed)
            file(REMOVE "${tmp}")
            if(was_changed)
                list(APPEND blocked "${abs}")
            endif()
        endforeach()

        # Files the command itself is about to stage
        if(stages_changed)
            foreach(rel ${changed} ${untracked})
                set(abs "${top}/${rel}")
                if(NOT EXISTS "${abs}" OR IS_DIRECTORY "${abs}")
                    continue()
                endif()
                file(REAL_PATH "${abs}" abs)
                list(FIND blocked "${abs}" is_blocked)
                if(NOT is_blocked EQUAL -1)
                    continue()
                endif()
                muse_cpp_style_applies("${abs}" "${top}" applies)
                if(applies)
                    muse_cpp_format("${abs}" was_changed)
                    if(was_changed)
                        list(APPEND formatted "${abs}")
                    endif()
                endif()
            endforeach()
        endif()

        if(top STREQUAL MF_ROOT AND EXISTS "${top}/tools/docs/module_index.cmake")
            _muse_update_module_table("${top}" "${changed}" ${stages_changed})
        endif()
    endforeach()

    if(blocked)
        list(JOIN blocked "\n  " blocked_text)
        string(CONCAT reason
            "muse hooks: commit refused. These staged C++ files are not formatted, and also have "
            "unstaged changes, so the hook left them as they are:\n  ${blocked_text}\n"
            "Format each with `cmake -P <framework>/tools/codestyle/format_file.cmake <file>` "
            "(<framework> is muse/ in a consumer). Then stage only the part that belongs in this "
            "commit, for example with `git add -p <file>`, or the whole file if all its changes "
            "belong in it, and commit again.")
        muse_hook_deny("${reason}")
        return()
    endif()
    if(restaged)
        list(JOIN restaged "\n  " restaged_text)
        message(NOTICE "muse hooks: updated and staged again:\n  ${restaged_text}")
    endif()
    if(formatted)
        list(JOIN formatted "\n  " formatted_text)
        message(NOTICE "muse hooks: updated in the working tree:\n  ${formatted_text}")
    endif()
endfunction()
