/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2027 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <QQuickItem>
#include <QQuickWindow>

#include "ui/tests/mocks/mainwindowmock.h"

#include "../dropdownview.h"
#include "../menuview.h"
#include "../popupview.h"

using namespace muse::uicomponents;

namespace {
constexpr int PADDING = 10;
constexpr int MENU_SCREEN_MARGIN = 16;
// Small enough to fit beside an item in the middle of the 240x320 screen of the "minimal" platform
constexpr QSizeF CONTENT(60, 40);
constexpr QSizeF PARENT(40, 20);

template<typename View>
class TestView : public View
{
public:
    TestView()
    {
        this->setPadding(PADDING);
        this->setContentItem(&m_content);
        m_content.setSize(CONTENT + QSizeF(PADDING * 2, PADDING * 2));

        this->mainWindow.set(std::make_shared<testing::NiceMock<muse::ui::MainWindowMock> >());
    }

    QRectF screen() const { return this->currentScreenGeometry(); }

    /// Where the content ends up, derived from the position of the window
    QRectF place()
    {
        this->updateGeometry();
        return QRectF(this->m_globalPos + QPointF(PADDING, PADDING), CONTENT);
    }

private:
    QQuickItem m_content;
};
}

class UiComponents_PopupPlacementTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_window.setPosition(0, 0);
        m_parent.setParentItem(m_window.contentItem());
        m_parent.setSize(PARENT);
    }

    template<typename View>
    QRectF putParentAt(View& view, qreal x, qreal y)
    {
        m_parent.setPosition(QPointF(x, y));
        view.setParentItem(&m_parent);
        return QRectF(m_parent.mapToGlobal(QPointF(0, 0)), m_parent.size());
    }

    QQuickWindow m_window;
    QQuickItem m_parent;
};

TEST_F(UiComponents_PopupPlacementTests, Popup_TouchesParent)
{
    TestView<PopupView> popup;
    popup.setShowArrow(false);
    const QPointF center = popup.screen().center();
    const QRectF parent = putParentAt(popup, center.x(), center.y());

    popup.setPlacementPolicies(PopupView::PlacementPolicy::PreferBelow);
    EXPECT_EQ(popup.place().topLeft(), parent.bottomLeft());

    popup.setPlacementPolicies(PopupView::PlacementPolicy::PreferAbove);
    EXPECT_EQ(popup.place().bottomLeft(), parent.topLeft());

    popup.setPlacementPolicies(PopupView::PlacementPolicy::PreferRight);
    EXPECT_EQ(popup.place().topLeft(), parent.topRight());

    popup.setPlacementPolicies(PopupView::PlacementPolicy::PreferLeft);
    EXPECT_EQ(popup.place().topRight(), parent.topLeft());
}

TEST_F(UiComponents_PopupPlacementTests, Popup_DistanceToParent)
{
    TestView<PopupView> popup;
    popup.setDistanceToParent(3);
    const QPointF center = popup.screen().center();
    const QRectF parent = putParentAt(popup, center.x(), center.y());

    popup.setShowArrow(false);
    EXPECT_EQ(popup.place().top(), parent.bottom() + 3);

    // The arrow needs the whole padding
    popup.setShowArrow(true);
    EXPECT_EQ(popup.place().top(), parent.bottom() + PADDING);
}

TEST_F(UiComponents_PopupPlacementTests, Popup_LocalPositionIsThatOfContent)
{
    TestView<PopupView> popup;
    const QPointF center = popup.screen().center();
    const QRectF parent = putParentAt(popup, center.x(), center.y());
    popup.setLocalX(-7);

    for (bool showArrow : { false, true }) {
        popup.setShowArrow(showArrow);
        EXPECT_EQ(popup.place().left(), parent.left() - 7);
    }
}

TEST_F(UiComponents_PopupPlacementTests, Popup_OnlyContentHasToFit)
{
    TestView<PopupView> popup;
    popup.setShowArrow(false);
    const QRectF screen = popup.screen();

    putParentAt(popup, screen.right() - PARENT.width(), screen.bottom() - PARENT.height() - CONTENT.height());
    QRectF content = popup.place();
    EXPECT_EQ(popup.popupPosition(), PopupPosition::Bottom);
    EXPECT_EQ(content.bottomRight(), screen.bottomRight());

    putParentAt(popup, screen.left() - 5, screen.bottom() - PARENT.height() - CONTENT.height() + 1);
    content = popup.place();
    EXPECT_EQ(popup.popupPosition(), PopupPosition::Top);
    EXPECT_EQ(content.left(), screen.left());
}

TEST_F(UiComponents_PopupPlacementTests, Popup_ShadowHasToFitAtTop)
{
    TestView<PopupView> popup;
    popup.setShowArrow(false);
    popup.setPlacementPolicies(PopupView::PlacementPolicy::PreferAbove);
    const QRectF screen = popup.screen();

    putParentAt(popup, screen.center().x(), screen.top() + PADDING + CONTENT.height());
    EXPECT_EQ(popup.place().top(), screen.top() + PADDING);
    EXPECT_EQ(popup.popupPosition(), PopupPosition::Top);

    putParentAt(popup, screen.center().x(), screen.top() + PADDING + CONTENT.height() - 1);
    popup.place();
    EXPECT_EQ(popup.popupPosition(), PopupPosition::Bottom);
}

TEST_F(UiComponents_PopupPlacementTests, Dropdown_FocusedItemCoversParent)
{
    TestView<DropdownView> dropdown;
    dropdown.setFocusItemY(20);
    const QPointF center = dropdown.screen().center();
    const QRectF parent = putParentAt(dropdown, center.x(), center.y());

    EXPECT_EQ(dropdown.place().topLeft(), parent.topLeft() - QPointF(0, 20));
}

TEST_F(UiComponents_PopupPlacementTests, Dropdown_MovesOnlyAsFarAsNeeded)
{
    TestView<DropdownView> dropdown;
    dropdown.setFocusItemY(0);
    const QRectF screen = dropdown.screen();

    // All positions around the one where the content just fits
    for (int overlap = -PADDING * 3; overlap <= PADDING * 3; ++overlap) {
        const QPointF fitting(screen.right() - CONTENT.width(), screen.bottom() - CONTENT.height());
        const QRectF parent = putParentAt(dropdown, fitting.x() + overlap, fitting.y() + overlap);

        const QPointF expected(std::min(parent.left(), fitting.x()), std::min(parent.top(), fitting.y()));
        EXPECT_EQ(dropdown.place().topLeft(), expected) << overlap;
    }

    putParentAt(dropdown, screen.left() - 5, screen.top());
    EXPECT_EQ(dropdown.place().topLeft(), screen.topLeft() + QPointF(0, PADDING));
}

TEST_F(UiComponents_PopupPlacementTests, Menu_OpensBelowAsLongAsContentFits)
{
    TestView<MenuView> menu;
    menu.setLocalY(PARENT.height());
    menu.setDesiredWidth(CONTENT.width());
    menu.setDesiredHeight(CONTENT.height());
    const QRectF screen = menu.screen();
    const qreal lowest = screen.bottom() - MENU_SCREEN_MARGIN - CONTENT.height() - PARENT.height();

    QRectF parent = putParentAt(menu, screen.right() - PARENT.width(), lowest);
    QRectF content = menu.place();
    EXPECT_EQ(menu.popupPosition(), PopupPosition::Bottom);
    EXPECT_EQ(content.top(), parent.bottom());
    EXPECT_EQ(content.right(), screen.right());

    parent = putParentAt(menu, screen.center().x(), lowest + 1);
    content = menu.place();
    EXPECT_EQ(menu.popupPosition(), PopupPosition::Top);
    EXPECT_EQ(content.bottomLeft(), parent.topLeft());
}

TEST_F(UiComponents_PopupPlacementTests, Menu_ShrinksToAvailableHeight)
{
    TestView<MenuView> menu;
    menu.setLocalY(PARENT.height());
    const QRectF screen = menu.screen();
    menu.setDesiredWidth(CONTENT.width());
    menu.setDesiredHeight(screen.height() * 2);
    const QRectF parent = putParentAt(menu, screen.center().x(), screen.center().y());

    const QPointF topLeft = menu.place().topLeft();
    EXPECT_EQ(menu.popupPosition(), PopupPosition::Right);
    EXPECT_EQ(topLeft, QPointF(parent.right(), screen.top() + MENU_SCREEN_MARGIN));
    EXPECT_EQ(menu.contentHeight(), screen.height() - MENU_SCREEN_MARGIN * 2);
}
