# SPDX-License-Identifier: GPL-3.0-only
# MuseScore/Audacity CLA applies
#
# Copyright (C) MuseScore/Audacity and others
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

set(MODULE_TEST muse_extensions_tests)

set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/extensionsloader_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/filedialog_tests.cpp
)

set(MODULE_TEST_LINK
    muse::extensions
    muse::ui
)

if (MUSE_MODULE_EXTENSIONS_QML)
    list(APPEND MODULE_TEST_SRC ${CMAKE_CURRENT_LIST_DIR}/extensionnavigation_tests.cpp)
    list(APPEND MODULE_TEST_LINK
        muse::extensions_qml
        muse::ui_qml
        Qt6::Qml
        Qt6::Quick
    )
endif()

include(SetupGTest)
