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

#include "dropdownview.h"

using namespace muse::uicomponents;

DropdownView::DropdownView(QQuickItem* parent)
    : PopupView(parent)
{
}

QRectF DropdownView::placeContent()
{
    const QRectF available = availableGeometry();

    // Put the focused item on top of the parent
    const QPointF topLeft = parentItem()->mapToGlobal(QPointF(0, 0)) + m_localPos - QPointF(0, focusItemY());
    QRectF content(topLeft, contentSize());

    if (content.bottom() > available.bottom()) {
        content.moveBottom(available.bottom());
    }

    if (content.left() < available.left()) {
        content.moveLeft(available.left());
    }

    if (content.right() > available.right()) {
        content.moveRight(available.right());
    }

    if (content.top() < available.top()) {
        content.moveTop(available.top());
    }

    return content;
}

int DropdownView::focusItemY() const
{
    return m_focusItemY;
}

void DropdownView::setFocusItemY(int newFocusItemY)
{
    if (m_focusItemY == newFocusItemY) {
        return;
    }

    m_focusItemY = newFocusItemY;
    emit focusItemYChanged();
}
