/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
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

#include "rcommand/typedcommand.h"

namespace muse::ui {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::Availability;

struct EscapeCommand {
    cprop_decl id = Command("command://navigation/escape");
    cprop_decl title = MnemonicString("navigation", "Escape");
    cprop_decl description = TranslatableString("navigation", "Navigate escape");
    cprop_decl availabilities = Availability::All;
};

struct NextSectionCommand {
    cprop_decl id = Command("command://navigation/next-section");
    cprop_decl title = MnemonicString("navigation", "Next section");
    cprop_decl description = TranslatableString("navigation", "Navigate next section");
    cprop_decl availabilities = Availability::All;
};

struct PrevSectionCommand {
    cprop_decl id = Command("command://navigation/prev-section");
    cprop_decl title = MnemonicString("navigation", "Previous section");
    cprop_decl description = TranslatableString("navigation", "Navigate previous section");
    cprop_decl availabilities = Availability::All;
};

struct NextPanelCommand {
    cprop_decl id = Command("command://navigation/next-panel");
    cprop_decl title = MnemonicString("navigation", "Next panel");
    cprop_decl description = TranslatableString("navigation", "Navigate next panel");
    cprop_decl availabilities = Availability::All;
};

struct PrevPanelCommand {
    cprop_decl id = Command("command://navigation/prev-panel");
    cprop_decl title = MnemonicString("navigation", "Previous panel");
    cprop_decl description = TranslatableString("navigation", "Navigate previous panel");
    cprop_decl availabilities = Availability::All;
};

//! NOTE Same as panel at the moment
struct NextTabCommand {
    cprop_decl id = Command("command://navigation/next-tab");
    cprop_decl title = MnemonicString("navigation", "Next tab");
    cprop_decl description = TranslatableString("navigation", "Navigate next tab");
    cprop_decl availabilities = Availability::All;
};

struct PrevTabCommand {
    cprop_decl id = Command("command://navigation/prev-tab");
    cprop_decl title = MnemonicString("navigation", "Previous tab");
    cprop_decl description = TranslatableString("navigation", "Navigate previous tab");
    cprop_decl availabilities = Availability::All;
};

struct RightCommand {
    cprop_decl id = Command("command://navigation/right");
    cprop_decl title = MnemonicString("navigation", "Right");
    cprop_decl description = TranslatableString("navigation", "Navigate right");
    cprop_decl availabilities = Availability::All;
};

struct LeftCommand {
    cprop_decl id = Command("command://navigation/left");
    cprop_decl title = MnemonicString("navigation", "Left");
    cprop_decl description = TranslatableString("navigation", "Navigate left");
    cprop_decl availabilities = Availability::All;
};

struct UpCommand {
    cprop_decl id = Command("command://navigation/up");
    cprop_decl title = MnemonicString("navigation", "Up");
    cprop_decl description = TranslatableString("navigation", "Navigate up");
    cprop_decl availabilities = Availability::All;
};

struct DownCommand {
    cprop_decl id = Command("command://navigation/down");
    cprop_decl title = MnemonicString("navigation", "Down");
    cprop_decl description = TranslatableString("navigation", "Navigate down");
    cprop_decl availabilities = Availability::All;
};

struct FirstControlCommand {
    cprop_decl id = Command("command://navigation/first-control");
    cprop_decl title = MnemonicString("navigation", "First control");
    cprop_decl description = TranslatableString("navigation", "Navigate first control");
    cprop_decl availabilities = Availability::All;
};

struct LastControlCommand {
    cprop_decl id = Command("command://navigation/last-control");
    cprop_decl title = MnemonicString("navigation", "Last control");
    cprop_decl description = TranslatableString("navigation", "Navigate last control");
    cprop_decl availabilities = Availability::All;
};

struct NextRowControlCommand {
    cprop_decl id = Command("command://navigation/nextrow-control");
    cprop_decl title = MnemonicString("navigation", "Next row control");
    cprop_decl description = TranslatableString("navigation", "Navigate next row control");
    cprop_decl availabilities = Availability::All;
};

struct PrevRowControlCommand {
    cprop_decl id = Command("command://navigation/prevrow-control");
    cprop_decl title = MnemonicString("navigation", "Previous row control");
    cprop_decl description = TranslatableString("navigation", "Navigate previous row control");
    cprop_decl availabilities = Availability::All;
};

struct TriggerControlCommand {
    cprop_decl id = Command("command://navigation/trigger-control");
    cprop_decl title = MnemonicString("navigation", "Trigger control");
    cprop_decl description = TranslatableString("navigation", "Navigate trigger control");
    cprop_decl availabilities = Availability::All;
};
}
