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
#include "extensionnavigation.h"

#include "ui/qml/Muse/Ui/navigationcontrol.h"
#include "ui/qml/Muse/Ui/navigationpanel.h"
#include "ui/qml/Muse/Ui/navigationsection.h"
#include "ui/qml/Muse/Ui/qmlaccessible.h"

#include "qtcontrolnavigation.h"

using namespace muse::extensions;
using namespace muse::ui;

//! NOTE The current item of a ListView, for example, has the focus only within the view
static bool isFocusedWithin(const QQuickItem* item, const QQuickItem* root)
{
    if (!item->hasFocus()) {
        return false;
    }

    for (const QQuickItem* parent = item->parentItem(); parent && parent != root; parent = parent->parentItem()) {
        if (parent->isFocusScope() && !parent->hasFocus()) {
            return false;
        }
    }

    return true;
}

ExtensionNavigation::ExtensionNavigation(QQuickItem* contentItem, NavigationSection* section, QObject* parent)
    : QObject(parent), m_contentItem(contentItem), m_section(section)
{
    update();

    //! NOTE The dialog activates its first control when it opens, but the extension might have chosen another one
    connect(section, qOverload<bool>(&AbstractNavigation::activeChanged), this, [this](bool active) {
        if (active && m_focusedControl) {
            NavigationControl* control = m_focusedControl;
            QMetaObject::invokeMethod(control, [control]() { control->requestActive(); }, Qt::QueuedConnection);
        }
    }, Qt::SingleShotConnection);
}

ExtensionNavigation::~ExtensionNavigation()
{
    for (NavigationPanel* panel : std::as_const(m_addedPanels)) {
        if (panel && panel->section() == m_section) {
            panel->setSection(nullptr);
        }
    }
}

void ExtensionNavigation::scheduleUpdate()
{
    if (m_updateScheduled) {
        return;
    }

    m_updateScheduled = true;
    QMetaObject::invokeMethod(this, &ExtensionNavigation::update, Qt::QueuedConnection);
}

void ExtensionNavigation::update()
{
    m_updateScheduled = false;

    if (!m_contentItem || !m_section) {
        return;
    }

    m_orderedPanels.clear();
    m_focusedControl.clear();

    int order = 0;
    visitItem(m_contentItem, order);

    m_addedPanels.removeIf([this](const QPointer<NavigationPanel>& panel) {
        if (panel && m_orderedPanels.contains(panel)) {
            return false;
        }
        if (panel && panel->section() == m_section) {
            panel->setSection(nullptr);
        }
        return true;
    });
}

void ExtensionNavigation::visitItem(QQuickItem* item, int& order, bool isInsideControl)
{
    //! NOTE Extensions can create controls at any time (Repeater, Loader, createObject)
    connect(item, &QQuickItem::childrenChanged, this, &ExtensionNavigation::scheduleUpdate, Qt::UniqueConnection);

    NavigationControl* control = item->findChild<NavigationControl*>(Qt::FindDirectChildrenOnly);
    if (!control && !isInsideControl) {
        control = QtControlNavigation::create(item, m_section->iocContext());
    }

    if (control) {
        addControl(control, item, order);
    }

    if (qobject_cast<QtControlNavigation*>(control)) {
        //! NOTE Don't look at the inner parts of a control, for example the text field of a ComboBox
        return;
    }

    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) {
        visitItem(child, order, isInsideControl || control);
    }
}

void ExtensionNavigation::addControl(NavigationControl* control, QQuickItem* item, int& order)
{
    NavigationPanel* panel = control->panel_property();
    if (!panel) {
        //! NOTE The Tab key moves between panels, so each control gets its own panel.
        //! It must be complete before the control is added,
        //! because the accessibility controller needs to know the parent first.
        panel = new NavigationPanel(m_section->iocContext(), item);
        panel->setName(control->name() + "Panel");
        panel->componentComplete();
        control->setPanel(panel);
        //! NOTE A panel without controls counts as disabled, which hides it from screen readers
        panel->accessible()->setState(accessibility::IAccessible::State::Enabled, true);
    }

    if (isFocusedWithin(item, m_contentItem)) {
        m_focusedControl = control;
    }

    if (panel->section() && panel->section() != m_section) {
        return;
    }

    if (m_orderedPanels.contains(panel)) {
        return;
    }

    m_orderedPanels.insert(panel);
    panel->setOrder(++order);

    if (!panel->section()) {
        panel->setSection(m_section);
        m_addedPanels.append(panel);
    }
}
