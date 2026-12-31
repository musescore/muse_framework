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

#include "ui/qml/Muse/Ui/qmlaccessible.h"

using namespace muse::ui;

namespace {
const muse::modularity::ContextPtr s_ctx = std::make_shared<muse::modularity::Context>(99);
}

TEST(Ui_QmlAccessibleTests, AccessibleSelectionCount_ReturnsZeroOrOne)
{
    AccessibleItem item(s_ctx);
    item.setText(QStringLiteral("hello world"));

    int start = 0;
    int end = 0;
    item.setSelectionStart(3);
    item.setSelectionEnd(3);
    EXPECT_EQ(item.accessibleSelectionCount(), 0);
    item.accessibleSelection(0, &start, &end);
    EXPECT_EQ(start, -1);
    EXPECT_EQ(end, -1);

    item.setSelectionStart(0);
    item.setSelectionEnd(5);
    item.setSelectedText(QStringLiteral("hello"));
    EXPECT_EQ(item.accessibleSelectionCount(), 1);
    item.accessibleSelection(0, &start, &end);
    EXPECT_EQ(start, 0);
    EXPECT_EQ(end, 5);
}

TEST(Ui_QmlAccessibleTests, AccessibleText_ExclusiveEndOnAllPlatforms)
{
    AccessibleItem item(s_ctx);
    item.setText(QStringLiteral("hello"));

    EXPECT_EQ(item.accessibleText(0, 0), QString());
    EXPECT_EQ(item.accessibleText(0, 1), QStringLiteral("h"));
    EXPECT_EQ(item.accessibleText(3, 1), QString());
    EXPECT_EQ(item.accessibleText(-1, 2), QString());
}

TEST(Ui_QmlAccessibleTests, AccessibleTextBeforeOffset_Boundaries)
{
    AccessibleItem item(s_ctx);
    item.setText(QStringLiteral("hello world"));

    int start = 0;
    int end = 0;
    EXPECT_EQ(item.accessibleTextBeforeOffset(-1, AccessibleItem::CharBoundary, &start, &end), QStringLiteral("d"));
    EXPECT_EQ(start, 10);
    EXPECT_EQ(end, 11);

    EXPECT_EQ(item.accessibleTextBeforeOffset(11, AccessibleItem::WordBoundary, &start, &end), QStringLiteral("world"));
    EXPECT_EQ(item.accessibleTextBeforeOffset(0, AccessibleItem::CharBoundary, &start, &end), QString());
    EXPECT_EQ(item.accessibleTextBeforeOffset(2, AccessibleItem::WordBoundary, &start, &end), QString());
    EXPECT_EQ(start, -1);
    EXPECT_EQ(end, -1);
}

TEST(Ui_QmlAccessibleTests, AccessibleTextAfterOffset_Boundaries)
{
    AccessibleItem item(s_ctx);
    item.setText(QStringLiteral("hello world"));

    int start = 0;
    int end = 0;
    EXPECT_EQ(item.accessibleTextAfterOffset(0, AccessibleItem::CharBoundary, &start, &end), QStringLiteral("e"));
    EXPECT_EQ(start, 1);
    EXPECT_EQ(end, 2);

    EXPECT_EQ(item.accessibleTextAfterOffset(11, AccessibleItem::CharBoundary, &start, &end), QString());
    EXPECT_EQ(start, -1);
    EXPECT_EQ(end, -1);
}

TEST(Ui_QmlAccessibleTests, AccessibleTextAtOffset_UsesOffsetAndBoundaryNotSelection)
{
    AccessibleItem item(s_ctx);
    item.setText(QStringLiteral("hello world\nsecond line"));
    item.setSelectionStart(0);
    item.setSelectionEnd(2);
    item.setSelectedText(QStringLiteral("he"));

    int start = -1;
    int end = -1;
    EXPECT_EQ(item.accessibleTextAtOffset(7, AccessibleItem::WordBoundary, &start, &end), QStringLiteral("world"));
    EXPECT_EQ(start, 6);
    EXPECT_EQ(end, 11);

    EXPECT_EQ(item.accessibleTextAtOffset(1, AccessibleItem::CharBoundary, &start, &end), QStringLiteral("e"));
    EXPECT_EQ(start, 1);
    EXPECT_EQ(end, 2);

    EXPECT_EQ(item.accessibleTextAtOffset(14, AccessibleItem::LineBoundary, &start, &end), QStringLiteral("second line"));
    EXPECT_EQ(item.accessibleTextAtOffset(0, AccessibleItem::NoBoundary, &start, &end), QStringLiteral("hello world\nsecond line"));
}
