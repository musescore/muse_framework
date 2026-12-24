/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include <gtest/gtest.h>

#include "types/translatablestring.h"
#include "types/mnemonicstring.h"

using namespace muse;

namespace {
constexpr TranslatableString kTitle("action", "Select items");
constexpr TranslatableString kEmpty;
constexpr MnemonicString kMnemonic("action", "Select");
constexpr TranslatableString kTitleCopy = kTitle;

static_assert(!kTitle.isEmpty());
static_assert(kTitle.isTranslatable());
static_assert(kEmpty.isEmpty());
static_assert(!kEmpty.isTranslatable());
static_assert(!kMnemonic.isEmpty());
static_assert(!kTitleCopy.isEmpty());
}

class Global_TranslatableStringTests : public ::testing::Test
{
public:
};

TEST_F(Global_TranslatableStringTests, Untranslatable)
{
    const TranslatableString fromLiteral = TranslatableString::untranslatable("Hello");
    EXPECT_FALSE(fromLiteral.isEmpty());
    EXPECT_FALSE(fromLiteral.isTranslatable());
    EXPECT_EQ(fromLiteral.translated(), String(u"Hello"));
    EXPECT_EQ(fromLiteral.untranslated(), String(u"Hello"));

    const TranslatableString fromString = TranslatableString::untranslatable(String(u"World"));
    EXPECT_EQ(fromString.translated(), String(u"World"));
}

TEST_F(Global_TranslatableStringTests, CopyAndArgAreIndependent)
{
    const TranslatableString original = TranslatableString::untranslatable("%1");
    TranslatableString copy = original;
    const TranslatableString withArg = original.arg(String(u"value"));

    EXPECT_EQ(original.translated(), String(u"%1"));
    EXPECT_EQ(copy.translated(), String(u"%1"));
    EXPECT_EQ(withArg.translated(), String(u"value"));

    copy = withArg;
    EXPECT_EQ(copy.translated(), String(u"value"));
    EXPECT_EQ(original.translated(), String(u"%1"));
}

TEST_F(Global_TranslatableStringTests, EqualityComparesKeys)
{
    const TranslatableString a("action", "One");
    const TranslatableString b("action", "Two");
    const TranslatableString c("action", "One");

    EXPECT_NE(a, b);
    EXPECT_EQ(a, c);
}
