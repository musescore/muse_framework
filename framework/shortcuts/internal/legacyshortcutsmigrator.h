/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include "global/types/retval.h"
#include "global/iglobalconfiguration.h"
#include "global/io/ifilesystem.h"
#include "modularity/ioc.h"
#include "rcommand/icompatactionsmapping.h"
#include "../ishortcutsconfiguration.h"
#include "../shortcutstypes.h"

namespace muse::shortcuts {
class LegacyShortcutsMigrator
{
    GlobalInject<IGlobalConfiguration> globalConfiguration;
    GlobalInject<io::IFileSystem> fileSystem;
    GlobalInject<IShortcutsConfiguration> configuration;
    GlobalInject<rcommand::ICompatActionsMapping> compatActionsMapping;

public:
    void migrateIfNeed();

private:
    io::path_t migratedMarkerPath() const;
    io::path_t legacyShortcutsUserPath() const;
    io::path_t legacyShortcutsDefaultPath() const;

    RetVal<ShortcutList> readLegacyShortcuts() const;
    bool writeShortcutsInNewFormat(const ShortcutList& shortcuts, const io::path_t& path) const;
};
}
