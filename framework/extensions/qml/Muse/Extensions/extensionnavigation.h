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

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QSet>

namespace muse::ui {
class NavigationControl;
class NavigationPanel;
class NavigationSection;
}

namespace muse::extensions {
//! NOTE A control takes part in keyboard navigation, and is visible to screen readers,
//! only if it belongs to a navigation panel of some navigation section.
//! Extensions have no access to the section of the dialog they are shown in,
//! so here we put their controls into it.
class ExtensionNavigation : public QObject
{
    Q_OBJECT

public:
    ExtensionNavigation(QQuickItem* contentItem, ui::NavigationSection* section, QObject* parent = nullptr);
    ~ExtensionNavigation() override;

private slots:
    void scheduleUpdate();
    void update();

private:
    void visitItem(QQuickItem* item, int& order, bool isInsideControl = false);
    void addControl(ui::NavigationControl* control, QQuickItem* item, int& order);

    QPointer<QQuickItem> m_contentItem;
    QPointer<ui::NavigationSection> m_section;
    QSet<QObject*> m_orderedPanels;
    QList<QPointer<ui::NavigationPanel> > m_addedPanels;
    QPointer<ui::NavigationControl> m_focusedControl;
    bool m_updateScheduled = false;
};
}
