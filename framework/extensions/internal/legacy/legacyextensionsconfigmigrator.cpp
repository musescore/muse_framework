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

#include "global/containers.h"
#include "global/io/file.h"

#include "extpluginsloader.h"

#include "log.h"

using namespace muse;
using namespace muse::extensions;
using namespace muse::extensions::legacy;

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

io::path_t LegacyExtensionsConfigMigrator::migratedMarkerPath() const
{
    return globalConfiguration()->userAppDataPath() + "/legacy_extensions_config_migrated";
}

io::path_t LegacyExtensionsConfigMigrator::legacyExtensionsConfigPath() const
{
    return configuration()->userPath() + "/config.json";
}

io::path_t LegacyExtensionsConfigMigrator::legacyPluginsConfigPath() const
{
    return globalConfiguration()->userAppDataPath() + "/plugins/plugins.json";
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

RetVal<std::map<Uri, ExtensionConfig> > LegacyExtensionsConfigMigrator::readExtensionsConfig() const
{
    ByteArray data;
    Ret ret = io::File::readFile(legacyExtensionsConfigPath(), data);
    if (!ret) {
        LOGE() << "failed read extensions config, err: " << ret.toString();
        return ret;
    }

    std::string err;
    const JsonDocument doc = JsonDocument::fromJson(data, &err);
    if (!err.empty() || !doc.isArray()) {
        LOGE() << "bad format of extensions config, err: " << err;
        return make_ret(Ret::Code::UnknownError);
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

    return RetVal<std::map<Uri, ExtensionConfig> >::make_ok(configs);
}

RetVal<std::map<Uri, ExtensionConfig> > LegacyExtensionsConfigMigrator::readPluginsConfig() const
{
    ByteArray data;
    Ret ret = io::File::readFile(legacyPluginsConfigPath(), data);
    if (!ret) {
        LOGE() << "failed read plugins config, err: " << ret.toString();
        return ret;
    }

    std::string err;
    const JsonDocument doc = JsonDocument::fromJson(data, &err);
    if (!err.empty() || !doc.isArray()) {
        LOGE() << "bad format of plugins config, err: " << err;
        return make_ret(Ret::Code::UnknownError);
    }

    ExtPluginsLoader pluginsLoader;
    const std::map<std::string /*codeKey*/, Uri> uris = pluginsLoader.loadCodekeyUriMap(configuration()->pluginsDefaultPath(),
                                                                                        configuration()->pluginsUserPath());

    std::map<Uri, ExtensionConfig> configs;
    const JsonArray arr = doc.rootArray();
    for (size_t i = 0; i < arr.size(); ++i) {
        const JsonObject obj = arr.at(i).toObject();

        const std::string codeKey = obj.value("codeKey").toStdString();
        const Uri uri = muse::value(uris, codeKey);
        if (!uri.isValid()) {
            LOGW() << "not found plugin with codeKey: " << codeKey;
            continue;
        }

        ExtensionConfig config;
        config.enabled = obj.value("enabled").toBool();
        configs.insert({ uri, config });
    }

    return RetVal<std::map<Uri, ExtensionConfig> >::make_ok(configs);
}

void LegacyExtensionsConfigMigrator::migrateIfNeed()
{
    const io::path_t markerPath = migratedMarkerPath();
    if (fileSystem()->exists(markerPath)) {
        return;
    }

    if (!fileSystem()->exists(newConfigPath())) {
        RetVal<std::map<Uri, ExtensionConfig> > configs = RetVal<std::map<Uri, ExtensionConfig> >::make_ok({});
        if (fileSystem()->exists(legacyExtensionsConfigPath())) {
            configs = readExtensionsConfig();
        } else if (fileSystem()->exists(legacyPluginsConfigPath())) {
            if (!fileSystem()->exists(configuration()->pluginsUserPath())) {
                return;
            }
            configs = readPluginsConfig();
        }

        if (!configs.ret) {
            return;
        }

        if (!configs.val.empty()) {
            Ret ret = configuration()->setExtensionConfigs(configs.val);
            if (!ret) {
                LOGE() << "failed write migrated config, err: " << ret.toString();
                fileSystem()->remove(newConfigPath());
                return;
            }
        }
    }

    Ret ret = fileSystem()->writeFile(markerPath, ByteArray());
    if (!ret) {
        LOGE() << "failed write migration marker: " << markerPath << ", err: " << ret.toString();
    }
}
