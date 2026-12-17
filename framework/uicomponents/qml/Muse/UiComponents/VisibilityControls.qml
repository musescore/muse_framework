/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

RowLayout {
    id: root

    spacing: 2

    required property NavigationPanel navigationPanel
    required property int navigationRow

    property alias title: titleLabel.text
    property bool isRootControl: true

    property alias useVisibilityButton: visibilityBox.visible
    property alias isVisible: visibilityBox.isVisible
    property alias canChangeVisibility: visibilityBox.enabled

    property bool showDashIcon: false

    property bool isExpandable: false
    property bool isExpanded: false
    property bool isEnabled: true
    property bool makeRoomForExpandButton: root.expandableDepth !== 0
    property int expandableDepth: 0

    signal visibilityButtonClicked(var isVisibile);
    signal expandButtonClicked(var expand)
    signal settingsButtonClicked(var button)

    VisibilityBox {
        id: visibilityBox
        enabled: root.isEnabled

        Layout.alignment: Qt.AlignLeft
        Layout.preferredWidth: width

        objectName: "VisibleBtn"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 1

        onVisibleToggled: {
            root.visibilityButtonClicked(visibilityBox.isVisible)
        }
    }

    StyledIconLabel {
        id: dashIcon

        Layout.preferredWidth: visibilityBox.width
        Layout.alignment: Qt.AlignCenter

        visible: root.showDashIcon

        iconCode: IconCode.MINUS
        opacity: root.isVisible ? 1 : 0.75
    }

    FlatButton {
        id: expandButton

        Layout.leftMargin: 12 * root.expandableDepth

        // Keeps its place in the layout when there's nothing to expand
        visible: root.isExpandable || root.makeRoomForExpandButton
        opacity: root.isExpandable ? 1 : 0

        objectName: "ExpandBtn"
        enabled: root.isExpandable && root.isEnabled
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 2
        navigation.accessible.name: root.isExpanded
                                    //: Collapse a tree item
                                    ? qsTrc("global", "Collapse")
                                    //: Expand a tree item
                                    : qsTrc("global", "Expand")

        transparent: true
        icon: root.isExpanded ? IconCode.SMALL_ARROW_DOWN : IconCode.SMALL_ARROW_RIGHT

        onClicked: {
            root.expandButtonClicked(!root.isExpanded)
        }
    }

    StyledTextLabel {
        id: titleLabel

        Layout.fillWidth: true
        Layout.leftMargin: expandButton.visible ? 4 - root.spacing : 12 * root.expandableDepth + 4
        Layout.rightMargin: 8

        horizontalAlignment: Text.AlignLeft
        opacity: root.isVisible ? 1 : 0.75

        font: root.isRootControl && root.isVisible && root.isEnabled ? ui.theme.bodyBoldFont : ui.theme.bodyFont
    }
}
