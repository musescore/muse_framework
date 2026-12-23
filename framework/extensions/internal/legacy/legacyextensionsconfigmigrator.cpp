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
#include "legacyextensionsconfigmigrator.h"

#include <algorithm>
#include <map>

#include "global/io/file.h"

#include "log.h"

using namespace muse;
using namespace muse::extensions;

static const std::string EXEC_DISABLED("disabled");

static Uri convertLegacyUri(const Uri& uri)
{
    static const std::map<std::string, std::string> BUILTIN_URIS = {
        { "musescore://extensions/colornotes", "extension://notation/colornotes" },
        { "musescore://extensions/courtesy_accidentals", "extension://notation/courtesy_accidentals" },
    };

    const std::string str = uri.toString();
    std::map<std::string, std::string>::const_iterator it = BUILTIN_URIS.find(str);
    if (it != BUILTIN_URIS.cend()) {
        return Uri(it->second);
    }

    static const std::string LEGACY_PREFIX("musescore://extensions/v1");
    if (str.rfind(LEGACY_PREFIX, 0) != 0) {
        return uri;
    }

    // as ExtPluginsLoader::makeUri
    std::string path = str.substr(LEGACY_PREFIX.size());
    std::replace(path.begin(), path.end(), '.', '-');
    return Uri("extension://plugin/v1" + path);
}

io::path_t LegacyExtensionsConfigMigrator::legacyConfigPath() const
{
    return configuration()->userPath() + "/config.json";
}

io::path_t LegacyExtensionsConfigMigrator::newConfigPath() const
{
    return configuration()->userPath() + "/config2.json";
}

bool LegacyExtensionsConfigMigrator::isEnabled(const JsonObject& legacyEntry) const
{
    if (legacyEntry.contains("enabled")) {
        return legacyEntry.value("enabled").toBool();
    }

    const JsonArray actions = legacyEntry.value("actions").toArray();
    for (size_t i = 0; i < actions.size(); ++i) {
        const std::string execPoint = actions.at(i).toObject().value("exec_point").toStdString();
        if (!execPoint.empty() && execPoint != EXEC_DISABLED) {
            return true;
        }
    }

    return false;
}

void LegacyExtensionsConfigMigrator::migrateIfNeed()
{
    if (fileSystem()->exists(newConfigPath()) || !fileSystem()->exists(legacyConfigPath())) {
        return;
    }

    ByteArray data;
    Ret ret = io::File::readFile(legacyConfigPath(), data);
    if (!ret) {
        LOGE() << "failed read legacy config, err: " << ret.toString();
        return;
    }

    std::string err;
    const JsonDocument doc = JsonDocument::fromJson(data, &err);
    if (!err.empty() || !doc.isArray()) {
        LOGE() << "bad format of legacy config, err: " << err;
        return;
    }

    std::map<Uri, ExtensionConfig> configs;
    const JsonArray arr = doc.rootArray();
    for (size_t i = 0; i < arr.size(); ++i) {
        const JsonObject obj = arr.at(i).toObject();
        const Uri uri = convertLegacyUri(Uri(obj.value("uri").toStdString()));

        ExtensionConfig config;
        config.enabled = isEnabled(obj);
        configs.insert({ uri, config });
    }

    ret = configuration()->setExtensionConfigs(configs);
    if (!ret) {
        LOGE() << "failed write migrated config, err: " << ret.toString();
    }
}
