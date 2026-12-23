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

#include <QHoverEvent>
#include <QPointingDevice>
#include <QQuickWindow>

#include "uicomponents/qml/Muse/UiComponents/polylineplot.h"

using namespace muse::uicomponents;

namespace {
class TestPolylinePlot : public PolylinePlot
{
public:
    void hoverMove(const QPointF& pos)
    {
        QHoverEvent e(QEvent::HoverMove, pos, pos, pos);
        hoverMoveEvent(&e);
    }

    void hoverLeave()
    {
        QHoverEvent e(QEvent::HoverLeave, QPointF(-1, -1), QPointF(-1, -1), QPointF(-1, -1));
        hoverLeaveEvent(&e);
    }
};
}

class UiComponents_PolylinePlotTests : public ::testing::Test
{
public:
    void SetUp() override
    {
        //! A single point in the middle of a 100x100 plot
        m_plot.setParentItem(m_window.contentItem());
        m_plot.setXRangeFrom(0.0);
        m_plot.setXRangeTo(1.0);
        m_plot.setYRangeFrom(0.0);
        m_plot.setYRangeTo(1.0);
        m_plot.setSize(QSizeF(100, 100));
        m_plot.setPoints({ QPointF(0.5, 0.5) });
    }

    QQuickWindow m_window;
    TestPolylinePlot m_plot;
    const QPointF m_pointPx { 50, 50 };
};

TEST_F(UiComponents_PolylinePlotTests, HoverOverPoint_MakesItActive)
{
    //! [WHEN] The cursor is over the point
    m_plot.hoverMove(m_pointPx);

    //! [THEN] The point is active (ClipItem shows its tooltip)
    EXPECT_TRUE(m_plot.hasActivePoint());
}

TEST_F(UiComponents_PolylinePlotTests, ResizeAfterHoverLeave_DoesNotActivatePoint)
{
    //! [GIVEN] The cursor was over the point and then left the plot
    m_plot.hoverMove(m_pointPx);
    m_plot.hoverLeave();
    EXPECT_FALSE(m_plot.hasActivePoint());

    //! [WHEN] The plot is resized, and the point moves back under the last cursor position
    m_plot.setSize(QSizeF(120, 120));
    m_plot.setSize(QSizeF(100, 100));

    //! [THEN] No point is active
    EXPECT_FALSE(m_plot.hasActivePoint());
}

TEST_F(UiComponents_PolylinePlotTests, ResizeWithoutWindow_DoesNotActivatePoint)
{
    //! [GIVEN] The cursor is over the point
    m_plot.hoverMove(m_pointPx);
    ASSERT_TRUE(m_plot.hasActivePoint());

    //! [WHEN] The plot leaves its window (like a list delegate being destroyed) and is resized
    m_plot.setParentItem(nullptr);
    ASSERT_EQ(m_plot.window(), nullptr);
    m_plot.setSize(QSizeF(102, 102));

    //! [THEN] No point is active, so nothing opens a tooltip on the detached item
    EXPECT_FALSE(m_plot.hasActivePoint());
}

TEST_F(UiComponents_PolylinePlotTests, ResizeWhileHidden_DoesNotActivatePoint)
{
    //! [GIVEN] The cursor is over the point
    m_plot.hoverMove(m_pointPx);
    ASSERT_TRUE(m_plot.hasActivePoint());

    //! [WHEN] The plot is hidden without a hover leave and is resized
    m_plot.setVisible(false);
    m_plot.setSize(QSizeF(102, 102));

    //! [THEN] No point is active
    EXPECT_FALSE(m_plot.hasActivePoint());
}
