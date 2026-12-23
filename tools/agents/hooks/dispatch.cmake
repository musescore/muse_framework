# Entry point for all Claude Code hooks of Muse Framework and the consumers that
# include it as the muse/ submodule (MuseScore Studio, Audacity).
#
# A project registers this script in its committed .claude/settings.json;
# this script decides which handlers to run, so new handlers reach the consumers
# with a submodule update:
#
#   Muse Framework: cmake -P "$CLAUDE_PROJECT_DIR/tools/agents/hooks/dispatch.cmake" || exit 1
#   consumer:       cmake -P "$CLAUDE_PROJECT_DIR/muse/tools/agents/hooks/dispatch.cmake" || exit 1
#
# The PreToolUse registration for Bash starts cmake only for commands that
# contain "commit" (a bash `case` in the hook command), since starting cmake
# costs about 0.2 s on Windows, and only if cmake is on PATH; this script then
# checks the command more closely.
#
# Reads the hook input JSON from stdin and routes on hook_event_name and
# tool_name. Handlers are functions in files next to this one. They get the
# input in HOOK_INPUT and the paths in MF_ROOT and PROJECT_DIR (both real
# paths).
# - To refuse the tool call, a handler calls muse_hook_deny(<reason>): the hook
#   prints Claude Code's JSON decision, and Claude Code blocks the call and
#   shows the reason to the agent.
# - If a handler fails (message(FATAL_ERROR), cmake too old, no network for
#   uncrustify), the hook exits with 1: Claude Code shows the error to the user
#   and runs the command anyway. The hooks help; the CI checks enforce.

cmake_minimum_required(VERSION 3.20) # string(JSON), cmake_path

if(NOT DEFINED CMAKE_SCRIPT_MODE_FILE)
    message(FATAL_ERROR "This file is a script")
endif()

# Backslashes to slashes, Git Bash style /c/Users/... to C:/Users/...
function(muse_hook_normalize_path var)
    set(path "${${var}}")
    file(TO_CMAKE_PATH "${path}" path)
    if(WIN32 AND path MATCHES "^/([a-zA-Z])/")
        string(REGEX REPLACE "^/([a-zA-Z])/" "\\1:/" path "${path}")
    endif()
    set(${var} "${path}" PARENT_SCOPE)
endfunction()

# Refuses the tool call with reason (shown to the agent). Prints Claude Code's
# PreToolUse JSON on stdout, so handlers must not print anything else there
# (use message(NOTICE), which goes to stderr).
function(muse_hook_deny reason)
    set(json "{}")
    string(JSON json SET "${json}" hookSpecificOutput "{}")
    string(JSON json SET "${json}" hookSpecificOutput hookEventName "\"PreToolUse\"")
    string(JSON json SET "${json}" hookSpecificOutput permissionDecision "\"deny\"")
    string(REPLACE "\\" "\\\\" esc "${reason}")
    string(REPLACE "\"" "\\\"" esc "${esc}")
    string(REPLACE "\n" "\\n" esc "${esc}")
    string(REPLACE "\t" "\\t" esc "${esc}")
    string(JSON json SET "${json}" hookSpecificOutput permissionDecisionReason "\"${esc}\"")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${json}")
endfunction()

# --- Paths

get_filename_component(MF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
file(REAL_PATH "${MF_ROOT}" MF_ROOT)

if(DEFINED ENV{CLAUDE_PROJECT_DIR} AND NOT "$ENV{CLAUDE_PROJECT_DIR}" STREQUAL "")
    set(PROJECT_DIR "$ENV{CLAUDE_PROJECT_DIR}")
else()
    set(PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}") # current directory in script mode
endif()
muse_hook_normalize_path(PROJECT_DIR)
file(REAL_PATH "${PROJECT_DIR}" PROJECT_DIR)

# --- Hook input

# cmake -P has no command to read stdin, so let `cat` copy it
# (on Windows, `cat` comes with Git for Windows, which runs the hooks)
execute_process(
    COMMAND cat
    OUTPUT_VARIABLE HOOK_INPUT
    RESULT_VARIABLE CAT_RESULT
)
if(NOT CAT_RESULT EQUAL 0)
    message(FATAL_ERROR "muse hooks: cannot read the hook input from stdin (cat: ${CAT_RESULT})")
endif()

string(JSON HOOK_EVENT ERROR_VARIABLE JSON_ERROR GET "${HOOK_INPUT}" hook_event_name)
if(JSON_ERROR)
    message(FATAL_ERROR "muse hooks: no hook_event_name in the hook input: ${JSON_ERROR}")
endif()
string(JSON HOOK_TOOL ERROR_VARIABLE JSON_ERROR GET "${HOOK_INPUT}" tool_name)
if(JSON_ERROR)
    set(HOOK_TOOL "")
endif()

# --- Routes

if(HOOK_EVENT STREQUAL "PreToolUse" AND HOOK_TOOL STREQUAL "Bash")
    string(JSON HOOK_COMMAND ERROR_VARIABLE JSON_ERROR GET "${HOOK_INPUT}" tool_input command)
    if(NOT JSON_ERROR)
        # [path/]git [-C <dir>] [-c <name>=<value>] [--<option>] ... commit,
        # values quoted or not. Best effort: text that only mentions
        # "git commit" (echo, a heredoc) also matches, and then just formats.
        set(WS "[ \t\r\n]")
        set(GIT_WORD "([^ \t\r\n;&|\"']|\"[^\"]*\"|'[^']*')+")
        set(GIT_OPTS "(${WS}+(-[cC]${WS}+${GIT_WORD}|--[a-zA-Z-]+(=${GIT_WORD})?))*")
        set(MUSE_GIT "(^|[;&|(]|${WS})([^ \t\r\n;&|()]*/)?git${GIT_OPTS}${WS}+")
        if(HOOK_COMMAND MATCHES "${MUSE_GIT}commit(${WS}|[;&|)]|$)")
            include("${CMAKE_CURRENT_LIST_DIR}/cpp_style.cmake")
            include("${CMAKE_CURRENT_LIST_DIR}/commit_gate.cmake")
            include("${MF_ROOT}/tools/docs/module_index.cmake")
            muse_hook_commit_gate("${HOOK_COMMAND}")
        endif()
    endif()
endif()
