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

namespace muse::workspace {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Availability;
using muse::rcommand::Decoration;

struct SelectWorkspaceCommand {
    cprop_decl id = Command("command://workspace/select");
    cprop_decl title = MnemonicString("workspace", "Select workspace");
    cprop_decl description = TranslatableString("workspace", "Select workspace");
    cprop_decl availabilities = Availability::Internal;

    std::string name;

    cprop_decl input = FieldsScheme {
        Field{ "name", &SelectWorkspaceCommand::name, "Workspace name" },
    };
};

struct ConfigureWorkspacesCommand {
    cprop_decl id = Command("command://workspace/configure");
    cprop_decl title = MnemonicString("workspace", "Edit workspaces…");
    cprop_decl description = TranslatableString("workspace", "Edit workspaces");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::EDIT);
    cprop_decl availabilities = Availability::All;
};

struct CreateWorkspaceCommand {
    cprop_decl id = Command("command://workspace/create");
    cprop_decl title = MnemonicString("workspace", "Create new workspace");
    cprop_decl description = TranslatableString("workspace", "Create new workspace");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLUS);
    cprop_decl availabilities = Availability::All;
};
}
