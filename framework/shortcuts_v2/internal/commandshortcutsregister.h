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
#include <optional>
#include <unordered_map>

#include "../icommandshortcutsregister.h"

#include "global/async/asyncable.h"

#include "modularity/ioc.h"
#include "ishortcutsconfiguration.h"
#include "rcommand/commandtypes.h"
#include "rcommand/icommandsregister.h"
#include "multiwindows/imultiwindowsprovider.h"

namespace muse::shortcuts {
class CommandShortcutsRegister : public ICommandShortcutsRegister, public async::Asyncable
{
    GlobalInject<IShortcutsConfiguration> configuration;
    GlobalInject<mi::IMultiWindowsProvider> multiwindowsProvider;
    GlobalInject<rcommand::ICommandsRegister> commandsRegister;

public:
    CommandShortcutsRegister() = default;
    ~CommandShortcutsRegister() override = default;

    void init();

    const ShortcutList& shortcuts() const override;
    Ret updateShortcuts(const ShortcutList& shortcuts) override;
    void resetShortcuts() override;
    async::Notification shortcutsChanged() const override;

    Ret setAdditionalShortcuts(const std::string& context, const ShortcutList& shortcuts) override;

    void setCommandScope(const rcommand::Command& command, const std::string& scope) override;

    ShortcutList shortcutsForSequence(const std::string& sequence) const override;
    const Shortcut& shortcut(const rcommand::Command& command) const override;
    const Shortcut& defaultShortcut(const rcommand::Command& command) const override;

    Ret importFromFile(const io::path_t& filePath) override;
    Ret exportToFile(const io::path_t& filePath) const override;

    std::vector<std::string> availablePresets() const override;

    std::string currentPresetName() const override;
    void setCurrentPresetName(const std::string& presetName) override;
    async::Channel<std::string> currentPresetNameChanged() const override;

    bool isPresetEdited(const std::string& presetName) const override;
    bool canDeletePreset(const std::string& presetName) const override;
    void deletePreset(const std::string& presetName) override;

    // for testflow tests
    void reload(bool onlyDef = false) override;

private:

    std::string activeShortcutsName() const;
    io::path_t userShortcutsPath() const;

    std::string makeScope(const rcommand::Command& command) const;

    void applyShortcutsDiff(const std::string& shortcutsName, ShortcutList& shortcuts) const;
    ShortcutList makeDiff(const ShortcutList& shortcuts, const ShortcutList& defaultShortcuts) const;

    bool removeUserFile();

    bool readFromFile(ShortcutList& shortcuts, const io::path_t& path) const;
    bool writeToFile(const ShortcutList& shortcuts, const io::path_t& path) const;

    void mergeShortcuts(ShortcutList& shortcuts, const ShortcutList& defaultShortcuts) const;
    void mergeAdditionalShortcuts(ShortcutList& shortcuts);

    void removeNotAvailableCommands(ShortcutList& shortcuts);
    void makeUnique(ShortcutList& shortcuts);

    ShortcutList filterAndUpdateAdditionalShortcuts(const ShortcutList& shortcuts);

    void rebuild();

    ShortcutList m_shortcuts;
    ShortcutList m_defaultShortcuts;
    std::optional<ShortcutList> m_defaultShortcutsFromFile;
    std::optional<ShortcutList> m_userShortcutsFromFile;
    std::unordered_map<std::string, ShortcutList> m_additionalShortcutsMap;
    std::map<rcommand::Command, std::string> m_commandScopes;
    async::Notification m_shortcutsChanged;
};
}
