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

namespace muse::audio {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::Availability;
using muse::rcommand::Checkable;
using muse::rcommand::Decoration;

struct UseDriverModeCommand {
    cprop_decl id = Command("command://audio/dev/use-driver-mode");
    cprop_decl title = MnemonicString(TranslatableString::untranslatable("Use Driver Mode"));
    cprop_decl description = TranslatableString::untranslatable("Use Driver Mode (developer mode)");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::Internal;
};

struct UseHybridModeCommand {
    cprop_decl id = Command("command://audio/dev/use-hybrid-mode");
    cprop_decl title = MnemonicString(TranslatableString::untranslatable("Use Hybrid Mode"));
    cprop_decl description = TranslatableString::untranslatable("Use Hybrid Mode (developer mode)");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::Internal;
};
}
