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
#pragma once

#include <QtPlugin>

class QQuickItem;

namespace muse::ui {
/// A non-visual object that shows its content in an item of its own, possibly in another window than
/// the item it belongs to, such as a popup. Accessible items declared in such an object are
/// placed in that item rather than in the item the object belongs to.
class IAccessibleContentOwner
{
public:
    virtual ~IAccessibleContentOwner() = default;

    virtual QQuickItem* accessibleContentItem() const = 0;
};
}

#define MUSE_UI_IACCESSIBLECONTENTOWNER_IID "org.musescore.muse.ui.IAccessibleContentOwner"
Q_DECLARE_INTERFACE(muse::ui::IAccessibleContentOwner, MUSE_UI_IACCESSIBLECONTENTOWNER_IID)
