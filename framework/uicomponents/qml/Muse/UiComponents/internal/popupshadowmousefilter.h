/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#pragma once

#include <QObject>
#include <QPointer>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>

class QMouseEvent;

namespace muse::uicomponents {
/// The shadow of a popup is part of the popup's window, so the window system
/// sends it the mouse events there. This event filter for the popup's window
/// passes those events on to the parent's window, so that what lies under the
/// shadow can be used as if the shadow were not there.
class PopupShadowMouseFilter : public QObject
{
    Q_OBJECT

public:
    explicit PopupShadowMouseFilter(QObject* parent = nullptr);

    void setParentItem(QQuickItem* item);

    /// The width of the shadow around the content, or 0 to pass nothing on.
    void setShadowWidth(int width);

    /// To be called when the popup is hidden, after which it might not receive the rest of the events.
    void finish();

private:
    bool eventFilter(QObject* watched, QEvent* event) override;

    bool handleMouseEvent(QWindow* popupWindow, const QMouseEvent* event);
    void passOn(const QMouseEvent* event, QQuickWindow* window);
    void endHover();
    void endPress();

    QQuickWindow* parentWindow() const;

    QPointer<QQuickItem> m_parentItem;
    int m_shadowWidth = 0;

    bool m_isPassingHover = false;
    bool m_isPassingPress = false;

    // The release must come from the same device as the press, and go to the same window
    QPointer<QQuickWindow> m_pressWindow;
    QPointer<const QPointingDevice> m_pressDevice;
    QPointF m_pressGlobalPos;
    Qt::MouseButton m_pressButton = Qt::NoButton;
};
}
