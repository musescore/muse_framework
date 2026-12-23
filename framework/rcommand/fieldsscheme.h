/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore/Audacity CLA applies
 *
 * Copyright (C) MuseScore/Audacity and others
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

#include <optional>
#include <string_view>
#include <tuple>

#include "commandtypes.h"

namespace muse::rcommand {
template<typename S, typename T>
struct Field {
    std::string_view key;
    T S::* member = nullptr;
    TranslatableString label;
    TranslatableString description;
    std::optional<T> min;
    std::optional<T> max;
    Presence presence = Presence::Required;

    Field(std::string_view key, T S::* member, std::string_view description
          , Presence presence = Presence::Required)
        : key(key), member(member), description(TranslatableString::untranslatable(String::fromUtf8(description))),
        presence(presence) {}

    Field(std::string_view key, T S::* member, std::string_view description,
          const T& min, const T& max, Presence presence = Presence::Required)
        : key(key), member(member), description(TranslatableString::untranslatable(String::fromUtf8(description))),
        min(min), max(max), presence(presence) {}

    Field(std::string_view key, T S::* member, const TranslatableString& label, const TranslatableString& description
          , Presence presence = Presence::Required)
        : key(key), member(member), label(label), description(description), presence(presence) {}

    Field(std::string_view key, T S::* member, const TranslatableString& label, const TranslatableString& description,
          const T& min, const T& max, Presence presence = Presence::Required)
        : key(key), member(member), label(label), description(description), min(min), max(max), presence(presence) {}
};

//! NOTE Not `std::tuple<Field<S, T>...>`: deducing the arguments of that alias,
//! as `FieldsScheme { Field{ ... } }` does, crashes Apple clang 17 (Xcode 26.3).
template<typename ... F>
using FieldsScheme = std::tuple<F...>;
}
