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

#include <map>

#include "global/iglobalconfiguration.h"
#include "global/io/ifilesystem.h"
#include "global/serialization/json.h"
#include "global/types/retval.h"
#include "modularity/ioc.h"
#include "../../iextensionsconfiguration.h"

namespace muse::extensions::legacy {
class LegacyExtensionsConfigMigrator
{
    GlobalInject<IGlobalConfiguration> globalConfiguration;
    GlobalInject<io::IFileSystem> fileSystem;
    GlobalInject<IExtensionsConfiguration> configuration;

public:
    void migrateIfNeed();

private:
    io::path_t migratedMarkerPath() const;
    io::path_t legacyExtensionsConfigPath() const;
    io::path_t legacyPluginsConfigPath() const;
    io::path_t newConfigPath() const;

    RetVal<std::map<Uri, ExtensionConfig> > readExtensionsConfig() const;
    RetVal<std::map<Uri, ExtensionConfig> > readPluginsConfig() const;

    bool isEnabled(const JsonObject& legacyEntry) const;
};
}
