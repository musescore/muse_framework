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
#include "commandshortcutsregister.h"

#include "global/containers.h"
#include "global/stringutils.h"
#include "global/io/file.h"
#include "global/io/buffer.h"
#include "global/serialization/json.h"
#include "global/serialization/textstream.h"

#include "multiwindows/resourcelockguard.h"
#include "rcommand/commandtypes.h"

#include "log.h"

using namespace muse;
using namespace muse::shortcuts;
using namespace muse::async;
using namespace muse::rcommand;

static const std::string COMMAND_SHORTCUTS_TAG("CommandShortcuts");
static const std::string DEFAULT_SHORTCUTS_NAME("shortcuts");

namespace muse::shortcuts::command {
static const Shortcut& findShortcut(const ShortcutList& shortcuts, const Command& command)
{
    for (const Shortcut& shortcut : shortcuts) {
        if (shortcut.command == command) {
            return shortcut;
        }
    }

    static Shortcut null;
    return null;
}
}

void CommandShortcutsRegister::init()
{
    multiwindowsProvider()->resourceChanged().onReceive(this, [this](const std::string& resourceName) {
        if (resourceName == COMMAND_SHORTCUTS_TAG) {
            reload();
        }
    });

    configuration()->currentShortcutsPresetNameChanged().onReceive(this, [this](const std::string&) {
        reload();
    });

    commandsRegister()->commandInfoListChanged().onNotify(this, [this]() {
        rebuild();
    });

    reload();
}

void CommandShortcutsRegister::reload(bool onlyDef)
{
    TRACEFUNC;

    m_defaultShortcutsFromFile.reset();
    m_userShortcutsFromFile.reset();

    io::path_t defPath = configuration()->commandShortcutsAppDataPath(DEFAULT_SHORTCUTS_NAME);
    io::path_t userPath = userShortcutsPath();

    ShortcutList defaultShortcuts;
    if (readFromFile(defaultShortcuts, defPath)) {
        //! NOTE Platform and preset shortcuts files are diffs from the base one
        std::string defaultName = configuration()->defaultShortcutsName();
        if (defaultName != DEFAULT_SHORTCUTS_NAME) {
            applyShortcutsDiff(defaultName, defaultShortcuts);
        }

        std::string presetName = configuration()->currentShortcutsPresetName();
        if (!presetName.empty()) {
            applyShortcutsDiff(presetName, defaultShortcuts);
        }

        m_defaultShortcutsFromFile = std::move(defaultShortcuts);

        if (!onlyDef && io::File::exists(userPath)) {
            //! NOTE The user shortcut file may change, so we need to lock it
            mi::ReadResourceLockGuard guard(multiwindowsProvider(), COMMAND_SHORTCUTS_TAG);
            ShortcutList userShortcuts;
            if (readFromFile(userShortcuts, userPath)) {
                m_userShortcutsFromFile = std::move(userShortcuts);
            }
        }
    }

    rebuild();
}

void CommandShortcutsRegister::rebuild()
{
    TRACEFUNC;

    m_shortcuts.clear();
    m_defaultShortcuts.clear();

    if (!m_defaultShortcutsFromFile) {
        return;
    }

    m_defaultShortcuts = m_defaultShortcutsFromFile.value();

    //! NOTE Add the remaining available commands to the shortcuts
    std::set<Command> shortcutCommands;
    for (const Shortcut& sc : m_defaultShortcuts) {
        shortcutCommands.insert(sc.command);
    }
    std::vector<CommandInfo> commandInfos = commandsRegister()->commandInfoList();
    for (const CommandInfo& commandInfo : commandInfos) {
        if (!commandInfo.availabilities.testFlag(rcommand::Availability::Shortcut)) {
            continue;
        }

        if (shortcutCommands.find(commandInfo.command) == shortcutCommands.end()) {
            Shortcut sc;
            sc.command = commandInfo.command;
            sc.scope = makeScope(commandInfo.command);
            m_defaultShortcuts.push_back(std::move(sc));
        }
    }

    if (m_userShortcutsFromFile) {
        m_shortcuts = m_userShortcutsFromFile.value();
        mergeShortcuts(m_shortcuts, m_defaultShortcuts);
        mergeAdditionalShortcuts(m_shortcuts);
        removeNotAvailableCommands(m_shortcuts);
        makeUnique(m_shortcuts);
    } else {
        m_shortcuts = m_defaultShortcuts;
    }

    {
        //! NOTE Checking command availability.
        //! If a command is not available in the user file, it should have been filtered out earlier in the code.
        //! If a command is not available in the default shortcuts, the configuration file needs to be edited.
        for (const Shortcut& sc : m_defaultShortcuts) {
            const CommandInfo& info = commandsRegister()->commandInfo(sc.command);
            DO_ASSERT(info.availabilities.testFlag(rcommand::Availability::Shortcut));
        }

        for (const Shortcut& sc : m_shortcuts) {
            const CommandInfo& info = commandsRegister()->commandInfo(sc.command);
            DO_ASSERT(info.availabilities.testFlag(rcommand::Availability::Shortcut));
        }
    }

    m_shortcutsChanged.notify();
}

std::string CommandShortcutsRegister::makeScope(const rcommand::Command& command) const
{
    const std::string scope = muse::value(m_commandScopes, command);
    if (!scope.empty()) {
        return scope;
    }

    auto segments = command.pathSegments();
    IF_ASSERT_FAILED(!segments.empty()) {
        return {};
    }
    return strings::toUpper(segments.at(0));
}

std::string CommandShortcutsRegister::activeShortcutsName() const
{
    std::string presetName = configuration()->currentShortcutsPresetName();
    return presetName.empty() ? configuration()->defaultShortcutsName() : presetName;
}

io::path_t CommandShortcutsRegister::userShortcutsPath() const
{
    return configuration()->commandShortcutsUserAppDataPath(activeShortcutsName());
}

void CommandShortcutsRegister::applyShortcutsDiff(const std::string& shortcutsName, ShortcutList& shortcuts) const
{
    ShortcutList diff;
    if (!readFromFile(diff, configuration()->commandShortcutsAppDataPath(shortcutsName))) {
        return;
    }

    mergeShortcuts(diff, shortcuts);
    shortcuts = diff;
}

//! NOTE Scope and autoRepeat always take default values on merge, so only sequences are compared
ShortcutList CommandShortcutsRegister::makeDiff(const ShortcutList& shortcuts, const ShortcutList& defaultShortcuts) const
{
    ShortcutList diff;

    for (const Shortcut& sc : shortcuts) {
        auto it = std::find_if(defaultShortcuts.begin(), defaultShortcuts.end(), [&sc](const Shortcut& defSc) {
            return defSc.command == sc.command;
        });

        if (it == defaultShortcuts.end() || it->sequences != sc.sequences) {
            diff.push_back(sc);
        }
    }

    return diff;
}

bool CommandShortcutsRegister::removeUserFile()
{
    io::path_t path = userShortcutsPath();
    if (path.empty()) {
        return false;
    }

    bool ok = false;
    {
        mi::WriteResourceLockGuard guard(multiwindowsProvider(), COMMAND_SHORTCUTS_TAG);
        ok = io::File::remove(path);
    }

    if (!ok) {
        LOGE() << "failed remove file: " << path;
    }

    return ok;
}

void CommandShortcutsRegister::mergeShortcuts(ShortcutList& shortcuts, const ShortcutList& defaultShortcuts) const
{
    TRACEFUNC;

    ShortcutList needadd;
    for (const Shortcut& defSc : defaultShortcuts) {
        Shortcut scForAdd = defSc;
        bool found = false;

        for (Shortcut& sc : shortcuts) {
            //! NOTE If a user shortcut is found, set scope & auto repeat (always use default values)
            if (sc.command == defSc.command) {
                sc.scope = defSc.scope;
                sc.autoRepeat = defSc.autoRepeat;
                found = true;
            } else if (sc.scope == defSc.scope && defSc.command != rcommand::NONE_COMMAND) {
                for (const std::string& seq : sc.sequences) {
                    //! NOTE If user shortcut has sequence from default shortcut, remove the sequence from default shortcut
                    muse::remove_if(scForAdd.sequences, [&seq](const std::string& cmp){
                        return cmp == seq;
                    });
                }
            }
        }

        //! NOTE If no default shortcut is found in user shortcuts add def
        if (!found) {
            needadd.push_back(scForAdd);
        }
    }

    if (!needadd.empty()) {
        shortcuts.insert(shortcuts.end(), needadd.begin(), needadd.end());
    }
}

void CommandShortcutsRegister::mergeAdditionalShortcuts(ShortcutList& shortcuts)
{
    for (const auto& [context, additionalShortcuts] : m_additionalShortcutsMap) {
        mergeShortcuts(shortcuts, additionalShortcuts);
    }
}

void CommandShortcutsRegister::removeNotAvailableCommands(ShortcutList& shortcuts)
{
    ShortcutList availableShortcuts;
    for (const Shortcut& sc : shortcuts) {
        const CommandInfo& commandInfo = commandsRegister()->commandInfo(sc.command);
        if (commandInfo.availabilities.testFlag(rcommand::Availability::Shortcut)) {
            availableShortcuts.push_back(sc);
        }
    }
    shortcuts = availableShortcuts;
}

void CommandShortcutsRegister::makeUnique(ShortcutList& shortcuts)
{
    TRACEFUNC;

    const ShortcutList all = shortcuts;

    shortcuts.clear();

    for (const Shortcut& sc : all) {
        const Command& command = sc.command;

        auto it = std::find_if(shortcuts.begin(), shortcuts.end(), [command](const Shortcut& s) {
            return s.command == command;
        });

        if (it == shortcuts.end()) {
            shortcuts.push_back(sc);
            continue;
        }

        Shortcut& foundSc = *it;

        if (foundSc.scope != sc.scope) {
            LOGW() << "scope mismatch for command: " << sc.command << ", scope1: " << foundSc.scope << ", scope2: " << sc.scope;
        }

        foundSc.sequences.insert(foundSc.sequences.end(), sc.sequences.begin(), sc.sequences.end());
    }
}

ShortcutList CommandShortcutsRegister::filterAndUpdateAdditionalShortcuts(const ShortcutList& shortcuts)
{
    ShortcutList noAdditionalShortcuts = shortcuts;

    for (auto& [context, additionalShortcuts] : m_additionalShortcutsMap) {
        for (Shortcut& shortcut : additionalShortcuts) {
            auto it = std::find_if(shortcuts.begin(), shortcuts.end(),
                                   [&shortcut](const Shortcut& candidate) {
                return candidate.command == shortcut.command;
            });
            if (it != shortcuts.end()) {
                shortcut = *it;
                muse::remove(noAdditionalShortcuts, shortcut);
            }
        }
    }

    return noAdditionalShortcuts;
}

bool CommandShortcutsRegister::readFromFile(ShortcutList& shortcuts, const io::path_t& path) const
{
    TRACEFUNC;

    ByteArray data;
    Ret ret = io::File::readFile(path, data);
    if (!ret) {
        LOGE() << "failed read file: " << path << ", err: " << ret.toString();
        return false;
    }

    JsonDocument doc = JsonDocument::fromJson(data);
    if (!doc.isArray()) {
        LOGE() << "failed parse json: " << path;
        return false;
    }

    JsonArray rootArr = doc.rootArray();
    const size_t scopesCount = rootArr.size();
    for (size_t i = 0; i < scopesCount; ++i) {
        JsonValue value = rootArr.at(i);
        if (!value.isObject()) {
            LOGE() << "failed parse json: " << path;
            continue;
        }

        JsonObject obj = value.toObject();
        std::string scope = obj.value("scope").toStdString();

        JsonArray shortcutsArr = obj.value("shortcuts").toArray();
        for (size_t j = 0; j < shortcutsArr.size(); ++j) {
            JsonObject shortcutObj = shortcutsArr.at(j).toObject();
            Shortcut shortcut;
            shortcut.scope = scope;
            shortcut.command = rcommand::Command(shortcutObj.value("command").toStdString());
            shortcut.autoRepeat = shortcutObj.value("autorepeat", JsonValue(true)).toBool();
            JsonArray sequencesArr = shortcutObj.value("sequences").toArray();
            for (size_t k = 0; k < sequencesArr.size(); ++k) {
                shortcut.sequences.push_back(sequencesArr.at(k).toStdString());
            }
            shortcuts.push_back(std::move(shortcut));
        }
    }

    return true;
}

bool CommandShortcutsRegister::writeToFile(const ShortcutList& shortcuts, const io::path_t& path) const
{
    TRACEFUNC;

    if (path.empty()) {
        LOGE() << "failed write shortcuts: empty path";
        return false;
    }

    //! NOTE Json doesn't format very nicely and adds unnecessary escape characters, so we serialize manually.
    io::Buffer buf;
    {
        buf.open(io::IODevice::ReadWrite);
        TextStream s(&buf);

        // group shortcuts by scope
        struct Scope {
            std::string scope;
            ShortcutList shortcuts;
        };

        std::vector<Scope> scopes;
        for (const Shortcut& sc : shortcuts) {
            auto it = std::find_if(scopes.begin(), scopes.end(), [&sc](const Scope& scope) {
                return scope.scope == sc.scope;
            });
            if (it == scopes.end()) {
                scopes.push_back({ sc.scope, { sc } });
            } else {
                it->shortcuts.push_back(sc);
            }
        }

        // serialize scopes

        auto escapeSeq = [](const std::string& seq) {
            std::string escaped = seq;
            muse::strings::replace(escaped, "\\", "\\\\");
            muse::strings::replace(escaped, "\"", "\\\"");
            return escaped;
        };
        s << "[\n";
        for (size_t si = 0; si < scopes.size(); ++si) {
            const Scope& scope = scopes.at(si);
            s << "  {\n";
            s << "    \"scope\": \"" << scope.scope << "\",\n";
            s << "    \"shortcuts\": [\n";
            size_t ci = 0;
            for (const Shortcut& sc : scope.shortcuts) {
                s << "      {";
                s << "\"command\": \"" << sc.command.toString() << "\", ";
                s << " \"sequences\": [";
                for (size_t i = 0; i < sc.sequences.size(); ++i) {
                    s << "\"" << escapeSeq(sc.sequences.at(i)) << "\"";
                    if (i < sc.sequences.size() - 1) {
                        s << ",";
                    }
                }
                s << "]";
                if (!sc.autoRepeat) {
                    s << ", \"autorepeat\": false";
                }
                s << "}";
                if (++ci < scope.shortcuts.size()) {
                    s << ",";
                }
                s << "\n";
            }
            s << "    ]\n";
            s << "  }";
            if (si < scopes.size() - 1) {
                s << ",";
            }
            s << "\n";
        }
        s << "]";
        s.flush();
    }

    Ret ret;
    {
        mi::WriteResourceLockGuard guard(multiwindowsProvider(), COMMAND_SHORTCUTS_TAG);
        ret = io::File::writeFile(path, buf.data());
    }

    LOGD() << "write shortcuts to file: " << path;

    if (!ret) {
        LOGE() << ret.toString();
    }

    return ret;
}

const ShortcutList& CommandShortcutsRegister::shortcuts() const
{
    return m_shortcuts;
}

Ret CommandShortcutsRegister::updateShortcuts(const ShortcutList& shortcuts)
{
    TRACEFUNC;

    for (const Shortcut& sc : shortcuts) {
        auto it = std::find_if(m_shortcuts.begin(), m_shortcuts.end(), [&sc](const Shortcut& candidate) {
            return candidate.command == sc.command;
        });
        if (it != m_shortcuts.end()) {
            *it = sc;
        }
    }

    ShortcutList needToWrite = filterAndUpdateAdditionalShortcuts(m_shortcuts);
    ShortcutList diff = makeDiff(needToWrite, m_defaultShortcuts);

    bool ok = false;
    if (diff.empty()) {
        ok = removeUserFile();
    } else {
        ok = writeToFile(diff, userShortcutsPath());
    }

    if (ok) {
        if (m_userShortcutsFromFile) {
            for (const Shortcut& sc : m_userShortcutsFromFile.value()) {
                const CommandInfo& commandInfo = commandsRegister()->commandInfo(sc.command);
                if (!commandInfo.availabilities.testFlag(rcommand::Availability::Shortcut)) {
                    diff.push_back(sc);
                }
            }
        }

        m_userShortcutsFromFile = std::move(diff);
        m_shortcutsChanged.notify();
    }

    return ok;
}

void CommandShortcutsRegister::resetShortcuts()
{
    //! NOTE Even if the removal failed, reload to keep the state in sync with the file
    removeUserFile();
    reload();
}

Notification CommandShortcutsRegister::shortcutsChanged() const
{
    return m_shortcutsChanged;
}

Ret CommandShortcutsRegister::setAdditionalShortcuts(const std::string& context, const ShortcutList& shortcuts)
{
    m_additionalShortcutsMap[context] = shortcuts;

    mergeShortcuts(m_shortcuts, m_additionalShortcutsMap[context]);
    m_shortcutsChanged.notify();

    return muse::make_ok();
}

void CommandShortcutsRegister::setCommandScope(const rcommand::Command& command, const std::string& scope)
{
    m_commandScopes[command] = scope;
}

ShortcutList CommandShortcutsRegister::shortcutsForSequence(const std::string& sequence) const
{
    ShortcutList list;
    for (const Shortcut& sh : m_shortcuts) {
        auto it = std::find(sh.sequences.cbegin(), sh.sequences.cend(), sequence);
        if (it != sh.sequences.cend()) {
            list.push_back(sh);
        }
    }
    return list;
}

const Shortcut& CommandShortcutsRegister::shortcut(const Command& command) const
{
    return command::findShortcut(m_shortcuts, command);
}

const Shortcut& CommandShortcutsRegister::defaultShortcut(const Command& command) const
{
    return command::findShortcut(m_defaultShortcuts, command);
}

Ret CommandShortcutsRegister::importFromFile(const io::path_t& filePath)
{
    io::path_t userPath = userShortcutsPath();
    if (userPath.empty()) {
        LOGE() << "failed import file: invalid user shortcuts path";
        return make_ret(Ret::Code::UnknownError);
    }

    {
        mi::WriteResourceLockGuard guard(multiwindowsProvider(), COMMAND_SHORTCUTS_TAG);
        Ret ret = io::File::copy(filePath, userPath, true);
        if (!ret) {
            LOGE() << "failed import file: " << ret.toString();
            return ret;
        }
    }

    reload();

    return make_ret(Ret::Code::Ok);
}

Ret CommandShortcutsRegister::exportToFile(const io::path_t& filePath) const
{
    return writeToFile(m_shortcuts, filePath);
}

std::vector<std::string> CommandShortcutsRegister::availablePresets() const
{
    return configuration()->availableShortcutsPresets();
}

std::string CommandShortcutsRegister::currentPresetName() const
{
    return configuration()->currentShortcutsPresetName();
}

void CommandShortcutsRegister::setCurrentPresetName(const std::string& presetName)
{
    configuration()->setCurrentShortcutsPresetName(presetName);
}

async::Channel<std::string> CommandShortcutsRegister::currentPresetNameChanged() const
{
    return configuration()->currentShortcutsPresetNameChanged();
}

bool CommandShortcutsRegister::isPresetEdited(const std::string& presetName) const
{
    std::string name = presetName.empty() ? configuration()->defaultShortcutsName() : presetName;
    return io::File::exists(configuration()->commandShortcutsUserAppDataPath(name));
}

bool CommandShortcutsRegister::canDeletePreset(const std::string& presetName) const
{
    if (presetName.empty()) {
        return false;
    }

    //! NOTE Built-in presets cannot be deleted
    return !muse::contains(configuration()->availableShortcutsPresets(), presetName);
}

void CommandShortcutsRegister::deletePreset(const std::string& presetName)
{
    if (!canDeletePreset(presetName)) {
        return;
    }

    io::path_t path = configuration()->commandShortcutsUserAppDataPath(presetName);
    if (path.empty()) {
        return;
    }

    bool ok = false;
    {
        mi::WriteResourceLockGuard guard(multiwindowsProvider(), COMMAND_SHORTCUTS_TAG);
        ok = io::File::remove(path);
    }

    if (!ok) {
        LOGE() << "failed remove file: " << path;
        return;
    }

    if (currentPresetName() == presetName) {
        setCurrentPresetName(std::string());
    }
}
