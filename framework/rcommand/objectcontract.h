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

#include <tuple>
#include <type_traits>

#include "fieldsscheme.h"

namespace muse::rcommand {
//! NOTE The primary template is complete on purpose.
//! A type without a contract has `defined == false`, rather than being an incomplete type.
template<typename T>
struct ObjectContract {
    static constexpr bool defined = false;
};

namespace internal {
//! NOTE `FieldsScheme` is an alias template, so it can't be matched as is.
//! This trait recognizes `std::tuple<Field<S, Ts>...>` and recovers `S`.
//! An empty scheme is not recognized: `std::tuple<>` does not mention `S`.
template<typename T>
struct FieldsSchemeTraits {
    static constexpr bool valid = false;
};

template<typename S, typename ... Ts>
struct FieldsSchemeTraits<std::tuple<Field<S, Ts>...> > {
    static constexpr bool valid = sizeof...(Ts) > 0;
    using Type = S;
};
}

template<typename T>
concept IsFieldsScheme = internal::FieldsSchemeTraits<std::remove_cvref_t<T> >::valid;

//! NOTE The struct type of a `FieldsScheme`, e.g. `Foo` for `FieldsScheme<Field<Foo, bool>, Field<Foo, int> >`.
template<typename T>
using FieldsSchemeType = typename internal::FieldsSchemeTraits<std::remove_cvref_t<T> >::Type;

// *INDENT-OFF* // Uncrustify doesn't understand `requires`
template<typename C>
concept IsObjectContract = requires {
    { C::schema } -> IsFieldsScheme<>;
};
// *INDENT-ON*

template<IsObjectContract C>
struct BaseObjectContract {
    using Type = FieldsSchemeType<decltype(C::schema)>;

    static constexpr bool defined = true;
    static inline const auto& schema = C::schema;
};

//! NOTE The struct type is deduced from the contract's `schema`.
#define DECLARE_OBJECT_CONTRACT(C) template<> struct ObjectContract<FieldsSchemeType<decltype(C::schema)> > : BaseObjectContract<C> {};
}
