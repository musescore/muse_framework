# Hook handler, run by dispatch.cmake before a Bash tool call that runs
# `git commit`: formats the C++ files that the commit takes, the same way
# MuseScore Studio's pre-commit hook does for people.
#
# Works in the repositories the command commits in, following `cd <dir>` and
# `git -C <dir>` in it. Other checkouts (the main checkout of a worktree, the
# muse/ submodule of a consumer when the commit is in the consumer) are left
# alone.
# - Staged files without unstaged changes are formatted and staged again.
# - Files that the command itself stages before the commit (`git add <paths>`,
#   `git commit -a`) are formatted in place, since the hook runs before the
#   command. Other changed files are left alone, also if a path is not known
#   (a variable in it) or only a part is staged (`git add -p`).
# - If a staged file needs formatting and also has unstaged changes, the commit
#   is refused: staging the formatted file would also stage those changes.
# - In the framework's own repository, if the commit changes a module README or
#   adds or removes a module, the module table in README.md is updated from the
#   files as they will be committed (tools/docs/module_index.cmake) and README.md
#   is staged again, unless it has other unstaged changes.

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

# Sets dir_var, a directory, to where `cd <word>` or `git -C <word>` leads from
# it, or to "" if that is not known. prefix is that of muse_shell_split().
function(_muse_change_dir prefix word dir_var)
    muse_shell_word(${prefix} "${word}" target)
    set(new_dir "")
    if(target_KNOWN AND NOT target STREQUAL "-" AND NOT ${dir_var} STREQUAL "")
        if(target MATCHES "${_MUSE_SH_TOPLEVEL}")
            _muse_git_toplevel("${${dir_var}}" top)
            string(REPLACE "${_MUSE_SH_TOPLEVEL}" "${top}" target "${target}")
        endif()
        muse_hook_normalize_path(target)
        cmake_path(ABSOLUTE_PATH target BASE_DIRECTORY "${${dir_var}}" NORMALIZE OUTPUT_VARIABLE new_dir)
    endif()
    set(${dir_var} "${new_dir}" PARENT_SCOPE)
endfunction()

# Appends to the caller's list of what the command stages: add_<n>_DIR,
# add_<n>_FLAG (-A, -u or empty) and add_<n>_PATHS, the pathspecs of one
# `git add` (empty: the whole repository)
macro(_muse_plan_add dir flag paths)
    set(add_${add_count}_DIR "${dir}")
    set(add_${add_count}_FLAG "${flag}")
    set(add_${add_count}_PATHS "${paths}")
    math(EXPR add_count "${add_count} + 1")
endmacro()

# Reads the arguments of `git add`: sets flag_var to -A, -u or empty, and
# paths_var to its pathspecs. Sets stages_var to FALSE if it stages nothing, or
# nothing that is known here.
function(_muse_parse_add prefix words flag_var paths_var stages_var)
    set(${stages_var} FALSE PARENT_SCOPE)
    set(flag "")
    set(paths "")
    set(has_unknown FALSE)
    set(has_magic FALSE)
    set(only_paths FALSE)
    set(skip FALSE)
    foreach(word ${words})
        if(skip)
            set(skip FALSE)
        elseif(word MATCHES "^[0-9]*[<>]+$")
            set(skip TRUE)
        elseif(word MATCHES "^[0-9]*[<>]")
            continue()
        elseif(only_paths OR NOT word MATCHES "^-")
            muse_shell_word(${prefix} "${word}" path)
            if(path MATCHES "^:")
                set(has_magic TRUE)
            endif()
            # [, ] and ; don't survive in a CMake list
            if(NOT path_KNOWN OR path MATCHES "${_MUSE_SH_TOPLEVEL}" OR path MATCHES "[][;]")
                set(has_unknown TRUE)
            elseif(word MATCHES "[*?]" AND NOT path MATCHES "^:")
                # The shell expands an unquoted glob: * doesn't match a slash,
                # and a directory that matches is staged with all that is in it
                list(APPEND paths ":(glob)${path}" ":(glob)${path}/**")
            else()
                list(APPEND paths "${path}")
            endif()
        elseif(word STREQUAL "--")
            set(only_paths TRUE)
        elseif(word MATCHES "^(--patch|--interactive|--edit|--dry-run|--intent-to-add|-[a-zA-Z]*[pienN][a-zA-Z]*)$")
            return()
        elseif(word MATCHES "^(--all|--no-ignore-removal|-[a-zA-Z]*A[a-zA-Z]*)$")
            set(flag "-A")
        elseif(word MATCHES "^(--update|-[a-zA-Z]*u[a-zA-Z]*)$")
            set(flag "-u")
        endif()
    endforeach()
    if(has_unknown AND (has_magic OR NOT paths))
        # Without the unknown one, exclusions could select other files
        return()
    endif()
    if(NOT paths AND NOT flag)
        return()
    endif()
    set(${flag_var} "${flag}" PARENT_SCOPE)
    set(${paths_var} "${paths}" PARENT_SCOPE)
    set(${stages_var} TRUE PARENT_SCOPE)
endfunction()

# Sets out_var to TRUE if the arguments of `git commit` have -a or --all
function(_muse_parse_commit words out_var)
    set(${out_var} FALSE PARENT_SCOPE)
    set(skip FALSE)
    foreach(word ${words})
        if(skip)
            set(skip FALSE)
        elseif(word STREQUAL "--")
            return()
        elseif(word STREQUAL "--all")
            set(${out_var} TRUE PARENT_SCOPE)
            return()
        elseif(word MATCHES "^--(message|file|author|date|template|reuse-message|reedit-message|fixup|squash|trailer|cleanup|pathspec-from-file)$")
            set(skip TRUE)
        elseif(word MATCHES "^-[a-zA-Z]")
            # Short options together, up to one that takes a value: -am "text"
            string(REGEX MATCH "^-[^mFcCtSu]*" flags "${word}")
            if(flags MATCHES "a")
                set(${out_var} TRUE PARENT_SCOPE)
                return()
            elseif(word MATCHES "^-[^mFcCtSu]*[mFcCt]$")
                set(skip TRUE)
            endif()
        endif()
    endforeach()
endfunction()

# Works out what command, run in cwd, commits: sets tops_var to the top levels
# of the repositories it commits in, and add_count and add_<n>_* (see
# _muse_plan_add) to what it stages before its last commit; the first
# first_commit_adds of them come before its first commit
function(_muse_read_command command cwd tops_var)
    muse_shell_split("${command}" sh)
    set(tops "")
    set(add_count 0)
    set(committed_adds 0)
    set(first_adds -1)
    set(depth 0)
    set(dir "${cwd}")
    math(EXPR last "${sh_COUNT} - 1")
    if(last LESS 0)
        set(${tops_var} "" PARENT_SCOPE)
        return()
    endif()
    foreach(i RANGE ${last})
        set(words "${sh_${i}}")
        if(words STREQUAL "(")
            set(dir_${depth} "${dir}")
            math(EXPR depth "${depth} + 1")
            continue()
        elseif(words STREQUAL ")")
            if(depth GREATER 0)
                math(EXPR depth "${depth} - 1")
                set(dir "${dir_${depth}}")
            endif()
            continue()
        endif()

        # The command name, after variables and words like `if` and `time`
        set(name "")
        while(words)
            list(POP_FRONT words name)
            if(NOT name MATCHES "^([A-Za-z_][A-Za-z0-9_]*=.*|if|then|elif|else|while|until|do|!|{|time|env|command|exec|sudo)$")
                break()
            endif()
            set(name "")
        endwhile()
        muse_shell_word(sh "${name}" name)

        if(name STREQUAL "cd" OR name STREQUAL "pushd")
            list(LENGTH words length)
            if(length GREATER 0)
                list(GET words 0 target)
                _muse_change_dir(sh "${target}" dir)
            else()
                set(dir "")
            endif()
            continue()
        elseif(name STREQUAL "popd")
            set(dir "")
            continue()
        elseif(NOT name MATCHES "(^|[/\\])git(\\.exe)?$")
            continue()
        endif()

        # git [-C <dir>] [-c <name>=<value>] [--<option>] ... <subcommand>
        set(git_dir "${dir}")
        set(subcommand "")
        while(words)
            list(POP_FRONT words word)
            if(word STREQUAL "-C" AND words)
                list(POP_FRONT words target)
                _muse_change_dir(sh "${target}" git_dir)
            elseif(word STREQUAL "-c" AND words)
                list(POP_FRONT words ignored)
            elseif(NOT word MATCHES "^-")
                set(subcommand "${word}")
                break()
            endif()
        endwhile()
        if(git_dir STREQUAL "" OR NOT subcommand MATCHES "^(add|stage|commit)$")
            continue()
        endif()

        if(subcommand STREQUAL "commit")
            _muse_git_toplevel("${git_dir}" top)
            if(top)
                list(APPEND tops "${top}")
                _muse_parse_commit("${words}" all)
                if(all)
                    _muse_plan_add("${top}" "-u" "")
                endif()
                set(committed_adds ${add_count})
                if(first_adds EQUAL -1)
                    set(first_adds ${add_count})
                endif()
            endif()
        else()
            _muse_parse_add(sh "${words}" flag paths stages)
            if(stages)
                _muse_plan_add("${git_dir}" "${flag}" "${paths}")
            endif()
        endif()
    endforeach()

    list(REMOVE_DUPLICATES tops)
    set(${tops_var} "${tops}" PARENT_SCOPE)
    set(add_count ${committed_adds} PARENT_SCOPE)
    set(first_commit_adds ${first_adds} PARENT_SCOPE)
    if(committed_adds GREATER 0)
        math(EXPR last "${committed_adds} - 1")
        foreach(i RANGE ${last})
            _muse_git_toplevel("${add_${i}_DIR}" top)
            set(add_${i}_TOP "${top}" PARENT_SCOPE)
            if(add_${i}_PATHS STREQUAL "")
                set(add_${i}_DIR "${top}")
            endif()
            foreach(field DIR FLAG PATHS)
                set(add_${i}_${field} "${add_${i}_${field}}" PARENT_SCOPE)
            endforeach()
        endforeach()
    endif()
endfunction()

# Sets out_var to the changed files of the repository top that the command
# stages with the first count of its adds (paths relative to top)
function(_muse_selected_files top count out_var)
    set(selected "")
    if(count GREATER 0)
        math(EXPR last "${count} - 1")
        foreach(i RANGE ${last})
            if(NOT add_${i}_TOP STREQUAL top)
                continue()
            endif()
            set(kinds --modified)
            if(NOT add_${i}_FLAG STREQUAL "-u")
                list(APPEND kinds --others --exclude-standard)
            endif()
            set(paths "${add_${i}_PATHS}")
            if(NOT paths)
                set(paths ".")
            endif()
            # Not _muse_git: a wrong path is for the command itself to report
            execute_process(
                COMMAND git -c core.quotepath=off -C "${add_${i}_DIR}" ls-files --full-name ${kinds} -- ${paths}
                OUTPUT_VARIABLE files ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
            )
            _muse_lines("${files}" files)
            list(APPEND selected ${files})
        endforeach()
        list(REMOVE_DUPLICATES selected)
    endif()
    set(${out_var} "${selected}" PARENT_SCOPE)
endfunction()

# Makes git, until ENV{GIT_INDEX_FILE} is unset, work on a copy of the index of
# the repository top in which the files are staged; sets index_var to
# the directory of the copy, for the caller to remove
function(_muse_use_future_index top files index_var)
    _muse_git(git_dir -C "${top}" rev-parse --absolute-git-dir)
    string(RANDOM LENGTH 12 id)
    set(copy_dir "${MF_ROOT}/_deps/muse_hooks/index-${id}")
    file(MAKE_DIRECTORY "${copy_dir}")
    if(EXISTS "${git_dir}/index")
        # file(COPY) keeps the modification time: git compares it with that of a
        # file to tell whether the file may have changed since it was staged
        file(COPY "${git_dir}/index" DESTINATION "${copy_dir}")
    endif()
    set(${index_var} "${copy_dir}" PARENT_SCOPE)
    set(ENV{GIT_INDEX_FILE} "${copy_dir}/index")
    list(JOIN files "\n" files)
    file(WRITE "${copy_dir}/files" "${files}\n")
    _muse_git(ignored --literal-pathspecs -C "${top}" add -A "--pathspec-from-file=${copy_dir}/files")
endfunction()

# Updates the module table in README.md of the framework repository top;
# appends to the restaged/formatted lists of the caller. Takes the table from
# the files as they will be committed: the index, with what the command stages
# itself, and only if they touch a module README or the set of modules.
function(_muse_update_module_table top changed_files selected)
    set(future_index "")
    if(selected)
        _muse_use_future_index("${top}" "${selected}" future_index)
    endif()
    _muse_module_table_from_index("${top}" index_changed)
    if(future_index)
        unset(ENV{GIT_INDEX_FILE})
        file(REMOVE_RECURSE "${future_index}")
    endif()
    _muse_stage_module_table("${top}" "${changed_files}" ${index_changed})
    set(restaged ${restaged} PARENT_SCOPE)
    set(formatted ${formatted} PARENT_SCOPE)
endfunction()

# Writes the module table to README.md from the current index; sets changed_var
# to TRUE if README.md changed
function(_muse_module_table_from_index top changed_var)
    set(${changed_var} FALSE PARENT_SCOPE)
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
    set(${changed_var} ${index_changed} PARENT_SCOPE)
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
    # Working directory of the command
    string(JSON cwd ERROR_VARIABLE json_error GET "${HOOK_INPUT}" cwd)
    if(json_error OR cwd STREQUAL "")
        set(cwd "${PROJECT_DIR}")
    endif()
    muse_hook_normalize_path(cwd)

    _muse_read_command("${command}" "${cwd}" tops)

    set(restaged "")
    set(formatted "")
    set(blocked "")
    foreach(top ${tops})
        _muse_git(staged -C "${top}" diff --cached --name-only --diff-filter=ACMR)
        _muse_lines("${staged}" staged)
        _muse_git(changed -C "${top}" diff --name-only --diff-filter=ACMR)
        _muse_lines("${changed}" changed)
        _muse_selected_files("${top}" ${add_count} selected)
        _muse_selected_files("${top}" ${first_commit_adds} selected_first)

        # Staged files; those that the command stages again before it commits are
        # handled below
        if(selected_first)
            list(REMOVE_ITEM staged ${selected_first})
        endif()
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
        foreach(rel ${selected})
            set(abs "${top}/${rel}")
            if(NOT EXISTS "${abs}" OR IS_DIRECTORY "${abs}")
                continue()
            endif()
            file(REAL_PATH "${abs}" abs)
            muse_cpp_style_applies("${abs}" "${top}" applies)
            if(applies)
                muse_cpp_format("${abs}" was_changed)
                if(was_changed)
                    list(APPEND formatted "${abs}")
                endif()
            endif()
        endforeach()

        if(top STREQUAL MF_ROOT AND EXISTS "${top}/tools/docs/module_index.cmake")
            _muse_update_module_table("${top}" "${changed}" "${selected}")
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
