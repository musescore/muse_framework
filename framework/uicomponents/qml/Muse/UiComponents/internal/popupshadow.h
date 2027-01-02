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

#pragma once

#include <QMarginsF>
#include <QPointF>
#include <QRectF>
#include <QWindow>

namespace muse::uicomponents {
/// The part of the popup's window that is not shadow, in global coordinates
inline QRectF popupContentRect(const QWindow* popup, int shadowWidth)
{
    return QRectF(popup->geometry()).marginsRemoved(QMarginsF(shadowWidth, shadowWidth, shadowWidth, shadowWidth));
}

inline bool isOnPopupShadowOverWindow(const QWindow* popup, int shadowWidth, const QWindow* window, const QPointF& globalPos)
{
    return QRectF(popup->geometry()).contains(globalPos)
           && !popupContentRect(popup, shadowWidth).contains(globalPos)
           && QRectF(window->geometry()).contains(globalPos);
}
}
