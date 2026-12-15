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

namespace muse::diagnostics {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::Availability;

struct SaveFilesCommand {
    cprop_decl id = Command("command://diagnostics/save-files");
    cprop_decl title = MnemonicString("diagnostics", "Save diagnostic files");
    cprop_decl description = TranslatableString("diagnostics", "Save diagnostic files");
    cprop_decl availabilities = Availability::All;
};

struct ShowPathsCommand {
    cprop_decl id = Command("command://diagnostics/show-paths");
    cprop_decl title = MnemonicString("diagnostics", "Show paths…");
    cprop_decl description = TranslatableString("diagnostics", "Show paths");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowProfilerCommand {
    cprop_decl id = Command("command://diagnostics/show-profiler");
    cprop_decl title = MnemonicString("diagnostics", "Show profiler…");
    cprop_decl description = TranslatableString("diagnostics", "Show profiler");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowGraphicsInfoCommand {
    cprop_decl id = Command("command://diagnostics/show-graphicsinfo");
    cprop_decl title = MnemonicString("diagnostics", "Show graphics info…");
    cprop_decl description = TranslatableString("diagnostics", "Show graphics info");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowNavigationTreeCommand {
    cprop_decl id = Command("command://diagnostics/show-navigation-tree");
    cprop_decl title = MnemonicString("diagnostics", "Show navigation tree…");
    cprop_decl description = TranslatableString("diagnostics", "Show navigation tree");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowAccessibleTreeCommand {
    cprop_decl id = Command("command://diagnostics/show-accessible-tree");
    cprop_decl title = MnemonicString("diagnostics", "Show accessibility tree…");
    cprop_decl description = TranslatableString("diagnostics", "Show accessibility tree");
    cprop_decl availabilities = Availability::Internal;
};

struct DumpAccessibleTreeCommand {
    cprop_decl id = Command("command://diagnostics/dump-accessible-tree");
    cprop_decl title = MnemonicString("diagnostics", "Dump accessibility tree to console");
    cprop_decl description = TranslatableString("diagnostics", "Dump accessibility tree to console");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowEngravingElementsCommand {
    cprop_decl id = Command("command://diagnostics/show-engraving-elements");
    cprop_decl title = MnemonicString("diagnostics", "Show engraving elements");
    cprop_decl description = TranslatableString("diagnostics", "Show engraving elements");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowEngravingUndoStackCommand {
    cprop_decl id = Command("command://diagnostics/show-engraving-undostack");
    cprop_decl title = MnemonicString("diagnostics", "Show engraving undo stack");
    cprop_decl description = TranslatableString("diagnostics", "Show engraving undo stack");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowEngravingStyleCommand {
    cprop_decl id = Command("command://diagnostics/show-engraving-style");
    cprop_decl title = MnemonicString("diagnostics", "Show engraving style options list");
    cprop_decl description = TranslatableString("diagnostics", "Show engraving style options list");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowActionsCommand {
    cprop_decl id = Command("command://diagnostics/show-actions");
    cprop_decl title = MnemonicString("diagnostics", "Show actions list");
    cprop_decl description = TranslatableString("diagnostics", "Show actions list");
    cprop_decl availabilities = Availability::Internal;
};

struct ShowRCommandsCommand {
    cprop_decl id = Command("command://diagnostics/show-rcommands");
    cprop_decl title = MnemonicString("diagnostics", "Show commands list");
    cprop_decl description = TranslatableString("diagnostics", "Show commands list");
    cprop_decl availabilities = Availability::Internal;
};
}
