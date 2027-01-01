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

#include "popupshadowmousefilter.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QQuickWindow>

using namespace muse::uicomponents;

PopupShadowMouseFilter::PopupShadowMouseFilter(QObject* parent)
    : QObject(parent)
{
}

void PopupShadowMouseFilter::setParentItem(QQuickItem* item)
{
    m_parentItem = item;
}

void PopupShadowMouseFilter::setShadowWidth(int width)
{
    m_shadowWidth = width;
}

void PopupShadowMouseFilter::finish()
{
    endHover();
    endPress();
}

bool PopupShadowMouseFilter::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseButtonRelease:
        if (QWindow* popupWindow = qobject_cast<QWindow*>(watched)) {
            return handleMouseEvent(popupWindow, static_cast<QMouseEvent*>(event));
        }
        break;
    case QEvent::Leave:
        endHover();
        break;
    default:
        break;
    }

    return false;
}

bool PopupShadowMouseFilter::handleMouseEvent(QWindow* popupWindow, const QMouseEvent* event)
{
    if (m_isPassingPress) {
        // Whoever got the press gets everything up to the release, wherever that is
        m_isPassingPress = event->buttons() != Qt::NoButton;
        passOn(event, m_pressWindow);
        return true;
    }

    const QRectF content = QRectF(QPointF(), popupWindow->size()).marginsRemoved(
        QMarginsF(m_shadowWidth, m_shadowWidth, m_shadowWidth, m_shadowWidth));
    QQuickWindow* window = parentWindow();
    const bool isPassable = m_shadowWidth > 0 && !content.contains(event->position())
                            && window && window->geometry().contains(event->globalPosition().toPoint());

    if (event->type() == QEvent::MouseMove) {
        if (isPassable && event->buttons() == Qt::NoButton) {
            m_isPassingHover = true;
            passOn(event, window);
        } else {
            endHover();
        }

        // The popup needs it too, to notice that the mouse has left its content
        return false;
    }

    if (isPassable && event->type() != QEvent::MouseButtonRelease) {
        const QPointer<PopupShadowMouseFilter> self(this);
        const QPointer<QWindow> popup(popupWindow);

        m_pressWindow = window;
        m_pressDevice = event->pointingDevice();
        m_pressGlobalPos = event->globalPosition();
        m_pressButton = event->button();
        passOn(event, window);

        if (self) {
            m_isPassingPress = true;

            // The press may have closed the popup
            if (!popup || !popup->isVisible()) {
                finish();
            }
        }

        return true;
    }

    return false;
}

void PopupShadowMouseFilter::passOn(const QMouseEvent* event, QQuickWindow* window)
{
    if (!window) {
        return;
    }

    QMouseEvent copy(event->type(), window->mapFromGlobal(event->globalPosition()), event->globalPosition(),
                     event->button(), event->buttons(), event->modifiers(), event->pointingDevice());
    copy.setTimestamp(event->timestamp());

    QCoreApplication::sendEvent(window, &copy);
}

void PopupShadowMouseFilter::endHover()
{
    if (!m_isPassingHover) {
        return;
    }

    m_isPassingHover = false;

    if (QQuickWindow* window = parentWindow()) {
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(window, &leave);
    }
}

void PopupShadowMouseFilter::endPress()
{
    if (!m_isPassingPress) {
        return;
    }

    m_isPassingPress = false;

    if (!m_pressDevice) {
        return;
    }

    const QMouseEvent release(QEvent::MouseButtonRelease, QPointF(), m_pressGlobalPos, m_pressButton, Qt::NoButton, Qt::NoModifier,
                              m_pressDevice);
    passOn(&release, m_pressWindow);
}

QQuickWindow* PopupShadowMouseFilter::parentWindow() const
{
    return m_parentItem ? m_parentItem->window() : nullptr;
}
