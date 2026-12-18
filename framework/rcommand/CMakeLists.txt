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
# along with this program. If not, see <https://www.gnu.org/licenses/>.

muse_create_module(muse_rcommand ALIAS muse::rcommand)

target_sources(muse_rcommand PRIVATE
    rcommandmodule.cpp
    rcommandmodule.h
    icommanddispatcher.h
    icommandsregister.h
    imodulecommandsregister.h
    icommandsstate.h
    imodulecommandsstate.h
    commandable.h
    commandtypes.h
    enumcontract.h
    fieldsscheme.h
    objectcontract.h
    typedcommand.h
    actiontocommand.h
    icompatactionsmapping.h

    internal/commanddispatcher.cpp
    internal/commanddispatcher.h
    internal/commandsregister.cpp
    internal/commandsregister.h
    internal/commandsstate.cpp
    internal/commandsstate.h
    internal/compatactionsmapping.cpp
    internal/compatactionsmapping.h
)

if (MUSE_MODULE_RCOMMAND_QML)
    add_subdirectory(qml/Muse/RCommand)
endif()

if (MUSE_MODULE_RCOMMAND_TESTS)
    add_subdirectory(tests)
endif()
