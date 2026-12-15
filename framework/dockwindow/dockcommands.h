/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) MuseScore Limited and others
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

#include "rcommand/typedcommand.h"

namespace muse::dock {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Availability;

struct SetOpenCommand {
    cprop_decl id = Command("command://dock/set-open");
    cprop_decl title = MnemonicString("dock", "Set Open");
    cprop_decl description = TranslatableString("dock", "Dock: Set Open");
    cprop_decl availabilities = Availability::Internal;

    std::string dockName;
    bool open = false;

    cprop_decl input = FieldsScheme {
        Field{ "dock_name", &SetOpenCommand::dockName, "Dock name" },
        Field{ "open", &SetOpenCommand::open, "Open" },
    };
};

struct ToggleCommand {
    cprop_decl id = Command("command://dock/toggle");
    cprop_decl title = MnemonicString("dock", "Toggle dock");
    cprop_decl description = TranslatableString("dock", "Dock: Toggle dock");
    cprop_decl availabilities = Availability::Internal;

    std::string dockName;

    cprop_decl input = FieldsScheme {
        Field{ "dock_name", &ToggleCommand::dockName, "Dock name" },
    };
};

struct ToggleFloatingCommand {
    cprop_decl id = Command("command://dock/toggle-floating");
    cprop_decl title = MnemonicString("dock", "Toggle dock floating");
    cprop_decl description = TranslatableString("dock", "Dock: Toggle dock floating");
    cprop_decl availabilities = Availability::Internal;

    std::string dockName;

    cprop_decl input = FieldsScheme {
        Field{ "dock_name", &ToggleFloatingCommand::dockName, "Dock name" },
    };
};

struct RestoreDefaultLayoutCommand {
    cprop_decl id = Command("command://dock/restore-default-layout");
    cprop_decl title = MnemonicString("dock", "Restore the &default layout");
    cprop_decl description = TranslatableString("dock", "Restore the default layout");
    cprop_decl availabilities = Availability::All;
};
}
