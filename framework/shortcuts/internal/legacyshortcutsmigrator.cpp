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
#include "legacyshortcutsmigrator.h"

#include <algorithm>
#include <map>
#include <set>

#include <QKeySequence>

#include "global/configreader.h"
#include "global/containers.h"
#include "global/serialization/json.h"
#include "global/serialization/xmlstreamreader.h"
#include "global/stringutils.h"
#include "global/types/uri.h"

#include "log.h"

using namespace muse;
using namespace muse::shortcuts;

namespace muse::shortcuts {
struct LegacyShortcut
{
    std::string action;
    std::vector<std::string> sequences;
    QKeySequence::StandardKey standardKey = QKeySequence::UnknownKey;
    bool autoRepeat = true;
};

using LegacyShortcutList = std::vector<LegacyShortcut>;
}

static const std::map<QKeySequence::StandardKey, QKeyCombination> SHORTCUTS_EXPAND_IGNORE_MAP = {
    { QKeySequence::StandardKey::HelpContents, Qt::Key_Help },
    { QKeySequence::StandardKey::Open, Qt::Key_Open },
    { QKeySequence::StandardKey::Close, Qt::Key_Close },
    { QKeySequence::StandardKey::Save, Qt::Key_Save },
    { QKeySequence::StandardKey::New, Qt::Key_New },
    { QKeySequence::StandardKey::Cut, Qt::Key_Cut },
    { QKeySequence::StandardKey::Copy, Qt::Key_Copy },
    { QKeySequence::StandardKey::Paste, Qt::Key_Paste },
    { QKeySequence::StandardKey::Undo, Qt::Key_Undo },
    { QKeySequence::StandardKey::Redo, Qt::Key_Redo },
    { QKeySequence::StandardKey::Forward, Qt::Key_Forward },
    { QKeySequence::StandardKey::Refresh, Qt::Key_Refresh },
    { QKeySequence::StandardKey::ZoomIn, Qt::Key_ZoomIn },
    { QKeySequence::StandardKey::ZoomOut, Qt::Key_ZoomOut },
    { QKeySequence::StandardKey::Find, Qt::Key_Find },
    { QKeySequence::StandardKey::SaveAs, (Qt::SHIFT | Qt::Key_Save) },
    { QKeySequence::StandardKey::Preferences, Qt::Key_Settings },
    { QKeySequence::StandardKey::Quit, Qt::Key_Exit },
    { QKeySequence::StandardKey::Cancel, Qt::Key_Cancel }
};

static void expandStandardKey(LegacyShortcut& shortcut)
{
    if (shortcut.standardKey == QKeySequence::UnknownKey) {
        return;
    }

    if (shortcut.sequences.empty()) {
        for (const QKeySequence& seq : QKeySequence::keyBindings(shortcut.standardKey)) {
            shortcut.sequences.push_back(seq.toString().toStdString());
        }
    }

    const QKeySequence ignoredSeq(muse::value(SHORTCUTS_EXPAND_IGNORE_MAP, shortcut.standardKey, QKeyCombination(Qt::Key_unknown)));
    muse::remove(shortcut.sequences, ignoredSeq.toString().toStdString());
}

static bool readLegacyFile(const ByteArray& data, LegacyShortcutList& shortcuts)
{
    TRACEFUNC;

    XmlStreamReader reader(data);

    reader.readNextStartElement();
    if (reader.name() != "Shortcuts") {
        return false;
    }

    while (reader.readNextStartElement()) {
        if (reader.name() != "SC") {
            reader.skipCurrentElement();
            continue;
        }

        LegacyShortcut shortcut;
        while (reader.readNextStartElement()) {
            if (reader.name() == "key") {
                shortcut.action = reader.readAsciiText();
            } else if (reader.name() == "std") {
                shortcut.standardKey = QKeySequence::StandardKey(reader.readInt());
            } else if (reader.name() == "seq") {
                shortcut.sequences.emplace_back(reader.readAsciiText());
            } else if (reader.name() == "autorepeat") {
                shortcut.autoRepeat = reader.readInt();
            } else {
                reader.skipCurrentElement();
            }
        }

        if (!shortcut.action.empty()) {
            expandStandardKey(shortcut);
            shortcuts.push_back(std::move(shortcut));
        }
    }

    if (reader.isError()) {
        LOGE() << "failed parse xml, err: " << reader.error();
        return false;
    }

    return true;
}

static bool isChanged(const LegacyShortcut& shortcut, const LegacyShortcutList& defaults)
{
    auto it = std::find_if(defaults.begin(), defaults.end(), [&shortcut](const LegacyShortcut& defSc) {
        return defSc.action == shortcut.action;
    });

    return it == defaults.end() || it->sequences != shortcut.sequences;
}

static std::optional<rcommand::CompatAction> extensionCompatAction(const std::string& legacyAction)
{
    static const std::map<std::string, std::string> BUILTIN_PATHS = {
        { "extensions/colornotes", "notation/colornotes" },
        { "extensions/courtesy_accidentals", "notation/courtesy_accidentals" },
    };

    static const std::string ACTION_PREFIX("action://");
    if (legacyAction.rfind(ACTION_PREFIX, 0) != 0) {
        return std::nullopt;
    }

    const UriQuery query(legacyAction);
    const std::string code = query.param("action").toString();
    if (code.empty()) {
        return std::nullopt;
    }

    std::string path = query.uri().path();
    static const std::string LEGACY_PREFIX("extensions/v1/");
    std::map<std::string, std::string>::const_iterator it = BUILTIN_PATHS.find(path);
    if (it != BUILTIN_PATHS.cend()) {
        path = it->second;
    } else if (path.rfind(LEGACY_PREFIX, 0) == 0) {
        path = "plugin/v1/" + path.substr(LEGACY_PREFIX.size());
        std::replace(path.begin(), path.end(), '.', '-');
    } else {
        return std::nullopt;
    }

    rcommand::CompatAction action;
    action.command = rcommand::Command("command://extension/" + path + "/" + code);
    return action;
}

void LegacyShortcutsMigrator::migrateIfNeed()
{
    const io::path_t markerPath = migratedMarkerPath();
    if (fileSystem()->exists(markerPath)) {
        return;
    }

    const std::string presetName = configuration()->currentShortcutsPresetName();
    const std::string shortcutsName = presetName.empty() ? configuration()->defaultShortcutsName() : presetName;
    const io::path_t userPath = configuration()->commandShortcutsUserAppDataPath(shortcutsName);
    if (!fileSystem()->exists(userPath)) {
        RetVal<ShortcutList> legacy = readLegacyShortcuts();
        if (!legacy.ret) {
            return;
        }

        if (!legacy.val.empty() && !writeShortcutsInNewFormat(legacy.val, userPath)) {
            return;
        }
    }

    Ret ret = fileSystem()->writeFile(markerPath, ByteArray());
    if (!ret) {
        LOGE() << "failed write migration marker: " << markerPath << ", err: " << ret.toString();
    }
}

io::path_t LegacyShortcutsMigrator::migratedMarkerPath() const
{
    return globalConfiguration()->userAppDataPath() + "/legacy_shortcuts_migrated";
}

io::path_t LegacyShortcutsMigrator::legacyShortcutsUserPath() const
{
    return globalConfiguration()->userAppDataPath() + "/shortcuts.xml";
}

io::path_t LegacyShortcutsMigrator::legacyShortcutsDefaultPath() const
{
    const Config config = ConfigReader::read(":/configs/shortcuts.cfg");
#if defined(Q_OS_MACOS)
    return config.value("shortcuts_mac").toPath();
#else
    return config.value("shortcuts").toPath();
#endif
}

RetVal<ShortcutList> LegacyShortcutsMigrator::readLegacyShortcuts() const
{
    TRACEFUNC;

    const io::path_t legacyPath = legacyShortcutsUserPath();
    const io::path_t defaultPath = legacyShortcutsDefaultPath();
    if (defaultPath.empty() || !fileSystem()->exists(legacyPath)) {
        return RetVal<ShortcutList>::make_ok({});
    }

    RetVal<ByteArray> legacyData = fileSystem()->readFile(legacyPath);
    LegacyShortcutList legacy;
    if (!legacyData.ret || !readLegacyFile(legacyData.val, legacy)) {
        LOGE() << "failed read legacy shortcuts: " << legacyPath;
        return make_ret(Ret::Code::UnknownError);
    }

    RetVal<ByteArray> defaultData = fileSystem()->readFile(defaultPath);
    LegacyShortcutList legacyDefaults;
    if (!defaultData.ret || !readLegacyFile(defaultData.val, legacyDefaults)) {
        LOGE() << "failed read legacy shortcuts: " << defaultPath;
        return make_ret(Ret::Code::UnknownError);
    }

    ShortcutList shortcuts;
    std::set<std::pair<rcommand::Command, std::string> > migrated;

    for (const LegacyShortcut& legacySc : legacy) {
        if (!isChanged(legacySc, legacyDefaults)) {
            continue;
        }

        std::optional<rcommand::CompatAction> action = compatActionsMapping()->compatAction(legacySc.action);
        if (!action) {
            action = extensionCompatAction(legacySc.action);
        }

        if (!action) {
            LOGW() << "No command found for the legacy action: " << legacySc.action;
            continue;
        }

        if (!migrated.insert({ action->command, action->scope }).second) {
            LOGW() << "Duplicate command for the legacy action: " << legacySc.action;
            continue;
        }

        Shortcut sc;
        sc.command = action->command;
        sc.scope = action->scope.empty() ? strings::toUpper(action->command.pathSegments().at(0)) : action->scope;
        sc.sequences = legacySc.sequences;
        sc.standardKey = legacySc.standardKey;
        sc.autoRepeat = legacySc.autoRepeat;

        shortcuts.push_back(std::move(sc));
    }

    return RetVal<ShortcutList>::make_ok(shortcuts);
}

bool LegacyShortcutsMigrator::writeShortcutsInNewFormat(const ShortcutList& shortcuts, const io::path_t& path) const
{
    std::map<std::string, JsonArray> scopes;
    for (const Shortcut& sc : shortcuts) {
        JsonArray sequences;
        for (const std::string& seq : sc.sequences) {
            sequences.append(seq);
        }

        JsonObject obj;
        obj.set("command", sc.command.toString());
        obj.set("sequences", sequences);
        if (!sc.autoRepeat) {
            obj.set("autorepeat", false);
        }

        scopes[sc.scope].append(obj);
    }

    JsonArray root;
    for (const auto& [scope, arr] : scopes) {
        JsonObject scopeObj;
        scopeObj.set("scope", scope);
        scopeObj.set("shortcuts", arr);
        root.append(scopeObj);
    }

    Ret ret = fileSystem()->writeFile(path, JsonDocument(root).toJson());
    if (!ret) {
        LOGE() << "failed write shortcuts: " << path << ", err: " << ret.toString();
        fileSystem()->remove(path);
    }

    return ret;
}
