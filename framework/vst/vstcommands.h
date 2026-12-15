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

namespace muse::vst {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Presence;
using muse::rcommand::Availability;
using muse::rcommand::Checkable;
using muse::rcommand::Decoration;

struct UseOldViewCommand {
    cprop_decl id = Command("command://vst/use-oldview");
    cprop_decl title = MnemonicString("vst", "Use old view");
    cprop_decl description = TranslatableString("vst", "Use old view");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::Internal;
};

struct UseNewViewCommand {
    cprop_decl id = Command("command://vst/use-newview");
    cprop_decl title = MnemonicString("vst", "Use new view");
    cprop_decl description = TranslatableString("vst", "Use new view");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::Internal;
};

struct OpenFxEditorCommand {
    cprop_decl id = Command("command://vst/open-fx-editor");
    cprop_decl title = MnemonicString("vst", "Open FX editor");
    cprop_decl description = TranslatableString("vst", "Open FX editor");
    cprop_decl availabilities = Availability::Internal;

    std::string resourceId;
    int trackId = -1;
    int chainOrder = 0;
    std::string operation = "open";

    cprop_decl input = FieldsScheme {
        Field{ "resourceId", &OpenFxEditorCommand::resourceId, "VST FX resource ID" },
        Field{ "trackId", &OpenFxEditorCommand::trackId, "Track ID (optional)", Presence::Optional },
        Field{ "chainOrder", &OpenFxEditorCommand::chainOrder, "FX chain order (optional)", Presence::Optional },
        Field{ "operation", &OpenFxEditorCommand::operation, "Editor operation: open or close (optional)", Presence::Optional },
    };
};

struct OpenInstrumentEditorCommand {
    cprop_decl id = Command("command://vst/open-instrument-editor");
    cprop_decl title = MnemonicString("vst", "Open instrument editor");
    cprop_decl description = TranslatableString("vst", "Open instrument editor");
    cprop_decl availabilities = Availability::Internal;

    std::string resourceId;
    int trackId = -1;
    std::string operation = "open";

    cprop_decl input = FieldsScheme {
        Field{ "resourceId", &OpenInstrumentEditorCommand::resourceId, "VST instrument resource ID" },
        Field{ "trackId", &OpenInstrumentEditorCommand::trackId, "Track ID (optional)", Presence::Optional },
        Field{ "operation", &OpenInstrumentEditorCommand::operation, "Editor operation: open or close (optional)", Presence::Optional },
    };
};
}
