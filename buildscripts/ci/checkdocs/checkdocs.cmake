if(NOT DEFINED CMAKE_SCRIPT_MODE_FILE)
    message(FATAL_ERROR "This file is a script")
endif()

# Docs that are generated or indexed must follow the tree:
# - the module table in README.md matches framework/ and the modules' README.md;
# - every docs/*.md is linked from AGENTS.md, the agents' index.

get_filename_component(MF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
include("${MF_ROOT}/tools/docs/module_index.cmake")

set(errors "")

if(NOT EXISTS "${MF_ROOT}/README.md")
    message(FATAL_ERROR "docs check failed: README.md, which has the module table, is missing")
endif()
muse_docs_update_module_index("${MF_ROOT}" WORKTREE changed)
if(changed)
    execute_process(COMMAND git -C "${MF_ROOT}" diff -- README.md)
    string(APPEND errors
        "The module table in README.md is out of date (diff above). Update it and commit:\n"
        "  cmake -P tools/docs/module_index.cmake\n")
endif()

file(GLOB docs RELATIVE "${MF_ROOT}" "${MF_ROOT}/docs/*.md")
file(READ "${MF_ROOT}/AGENTS.md" agents)
foreach(doc ${docs})
    string(FIND "${agents}" "(${doc})" pos)
    if(pos EQUAL -1)
        string(APPEND errors "${doc} is not in the docs table of AGENTS.md: add a row with when to read it.\n")
    endif()
endforeach()

if(errors)
    message(FATAL_ERROR "docs check failed:\n${errors}")
endif()
message(STATUS "docs check passed")
