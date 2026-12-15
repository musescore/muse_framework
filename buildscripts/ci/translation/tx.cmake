# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

# Pulls translations from or pushes source strings to Transifex.
#
# Downloads the Transifex CLI (https://github.com/transifex/cli) and runs it in the current directory,
# which must be the root of the app repository, with the configuration from its .tx/config.
# Works on Linux, macOS and Windows; needs only CMake.
#
# Usage (from the app repository root):
#   cmake -P muse/buildscripts/ci/translation/tx.cmake --pull|--push [--token <token>] [--tx_dir <dir>]
#
#   --pull     download the translations of the resources in .tx/config, overwriting local ones;
#              only the languages that already have a local file (a new language is added by adding its file)
#   --push     upload the source strings of the resources in .tx/config
#   --token    Transifex API token (default: the TX_TOKEN environment variable, otherwise ~/.transifexrc)
#   --tx_dir   where to put the Transifex CLI (default: $RUNNER_TEMP/tx on CI, build.tooldata/tx locally)

if(NOT DEFINED CMAKE_SCRIPT_MODE_FILE)
    message(FATAL_ERROR "This file is a script")
endif()

cmake_minimum_required(VERSION 3.19)

# Transifex CLI version, see https://github.com/transifex/cli/releases
set(TX_VERSION "v1.6.17")

###########################################
# Arguments
###########################################
# In script mode this is the current directory
set(ROOT "${CMAKE_CURRENT_BINARY_DIR}")

set(TX_ARGS "")
set(TOKEN "")
set(TX_DIR "")

# CMAKE_ARGV0 is cmake, 1 is -P, 2 is this script
set(i 3)
while(i LESS CMAKE_ARGC)
    set(arg "${CMAKE_ARGV${i}}")
    math(EXPR i "${i} + 1")

    if(arg STREQUAL "--pull" OR arg STREQUAL "--push")
        if(TX_ARGS)
            message(FATAL_ERROR "Only one of --pull and --push is allowed")
        endif()
        if(arg STREQUAL "--pull")
            set(TX_ARGS pull --force)
        else()
            set(TX_ARGS push --source)
        endif()
        continue()
    endif()

    if(NOT arg STREQUAL "--token" AND NOT arg STREQUAL "--tx_dir")
        # A value is not printed, it may be the token
        if(arg MATCHES "^--")
            message(FATAL_ERROR "Unknown parameter passed: ${arg}")
        else()
            message(FATAL_ERROR "Unexpected value passed")
        endif()
    endif()

    set(value "")
    if(i LESS CMAKE_ARGC)
        set(value "${CMAKE_ARGV${i}}")
    endif()
    if(value STREQUAL "" OR value MATCHES "^--")
        message(FATAL_ERROR "No value given for ${arg}")
    endif()
    math(EXPR i "${i} + 1")

    if(arg STREQUAL "--token")
        set(TOKEN "${value}")
    else()
        set(TX_DIR "${value}")
    endif()
endwhile()

if(NOT TX_ARGS)
    message(FATAL_ERROR "Neither --pull nor --push given")
endif()

if(NOT EXISTS "${ROOT}/.tx/config")
    message(FATAL_ERROR "${ROOT}/.tx/config not found, run the script from the app repository root")
endif()

if(NOT TX_DIR)
    if(DEFINED ENV{RUNNER_TEMP})
        file(TO_CMAKE_PATH "$ENV{RUNNER_TEMP}/tx" TX_DIR)
    else()
        set(TX_DIR "${ROOT}/build.tooldata/tx")
    endif()
endif()

# tx reads the token from TX_TOKEN itself; not passed as an argument, so that it is not printed
if(TOKEN)
    set(ENV{TX_TOKEN} "${TOKEN}")
elseif("$ENV{TX_TOKEN}" STREQUAL "")
    message(WARNING "No token given (--token or TX_TOKEN), tx will use ~/.transifexrc")
endif()

###########################################
# Platform
###########################################
set(TX_EXE "tx")
set(TX_EXT "tar.gz")
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(TX_OS "windows")
    set(TX_EXE "tx.exe")
    set(TX_EXT "zip")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(TX_OS "linux")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(TX_OS "darwin")
else()
    message(FATAL_ERROR "Unknown system: ${CMAKE_HOST_SYSTEM_NAME}")
endif()

# CMAKE_HOST_SYSTEM_PROCESSOR is not set in script mode
cmake_host_system_information(RESULT HOST_ARCH QUERY OS_PLATFORM)
string(TOLOWER "${HOST_ARCH}" HOST_ARCH)
if(HOST_ARCH MATCHES "^(x86_64|amd64|x64)$")
    set(TX_ARCH "amd64")
elseif(HOST_ARCH MATCHES "^(arm64|aarch64)$")
    set(TX_ARCH "arm64")
else()
    message(FATAL_ERROR "Unknown arch: ${HOST_ARCH}")
endif()

# There is no tx build for Windows on ARM; the x64 one runs under emulation
if(TX_OS STREQUAL "windows" AND TX_ARCH STREQUAL "arm64")
    set(TX_ARCH "amd64")
endif()

###########################################
# Download
###########################################
set(TX_PACKAGE "tx-${TX_OS}-${TX_ARCH}.${TX_EXT}")
set(TX_URL "https://github.com/transifex/cli/releases/download/${TX_VERSION}/${TX_PACKAGE}")

# A directory per version, so that a changed TX_VERSION is downloaded again
set(TX_DIR "${TX_DIR}/${TX_VERSION}")
set(TX_BIN "${TX_DIR}/${TX_EXE}")

if(NOT EXISTS "${TX_BIN}")
    message(STATUS "Downloading ${TX_URL}")
    # TLS_VERIFY is off by default before CMake 3.31, and the CLI is run with the token
    file(DOWNLOAD "${TX_URL}" "${TX_DIR}/${TX_PACKAGE}" TLS_VERIFY ON STATUS DOWNLOAD_STATUS)
    list(GET DOWNLOAD_STATUS 0 DOWNLOAD_CODE)
    if(NOT DOWNLOAD_CODE EQUAL 0)
        list(GET DOWNLOAD_STATUS 1 DOWNLOAD_ERROR)
        message(FATAL_ERROR "Failed to download ${TX_URL}: ${DOWNLOAD_ERROR}")
    endif()

    file(ARCHIVE_EXTRACT INPUT "${TX_DIR}/${TX_PACKAGE}" DESTINATION "${TX_DIR}" PATTERNS "${TX_EXE}")
    file(REMOVE "${TX_DIR}/${TX_PACKAGE}")

    if(NOT EXISTS "${TX_BIN}")
        message(FATAL_ERROR "${TX_EXE} not found in ${TX_PACKAGE}")
    endif()
endif()

execute_process(COMMAND "${TX_BIN}" --version COMMAND_ERROR_IS_FATAL ANY)

###########################################
# Run
###########################################
list(JOIN TX_ARGS " " TX_ARGS_STR)
message(STATUS "Running: tx ${TX_ARGS_STR}")
execute_process(
    COMMAND "${TX_BIN}" ${TX_ARGS}
    WORKING_DIRECTORY "${ROOT}"
    COMMAND_ERROR_IS_FATAL ANY
)
