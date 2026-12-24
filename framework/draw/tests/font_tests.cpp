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
#include <gtest/gtest.h>

#include <QFont>

#include "draw/types/font.h"

using namespace muse;
using namespace muse::draw;

class Draw_FontTests : public ::testing::Test
{
public:
};

TEST_F(Draw_FontTests, Weight_ToQFont)
{
    //! CHECK Font::Weight uses the Qt 5 scale, QFont the Qt 6 one
    Font f(u"Arial", Font::Type::Text);
    EXPECT_EQ(f.toQFont().weight(), QFont::Normal);

    f.setWeight(Font::Weight::Medium);
    EXPECT_EQ(f.toQFont().weight(), QFont::Medium);
    EXPECT_FALSE(f.toQFont().bold());
}

TEST_F(Draw_FontTests, Weight_RoundTrip)
{
    for (int weight = QFont::Thin; weight <= QFont::Black; weight += 100) {
        QFont qf("Arial");
        qf.setWeight(static_cast<QFont::Weight>(weight));

        EXPECT_EQ(Font::fromQFont(qf, Font::Type::Text).toQFont().weight(), weight);
    }
}

TEST_F(Draw_FontTests, Bold_WinsOverWeight)
{
    Font f(u"Arial", Font::Type::Text);
    f.setBold(true);
    EXPECT_EQ(f.toQFont().weight(), QFont::Bold);

    QFont boldFont("Arial");
    boldFont.setBold(true);
    f = Font::fromQFont(boldFont, Font::Type::Text);
    f.setBold(false);
    EXPECT_EQ(f.toQFont().weight(), QFont::Normal);
}
