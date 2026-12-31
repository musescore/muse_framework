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

import QtQuick

import Muse.Ui
import Muse.UiComponents
import Muse.Diagnostics

Rectangle {

    id: root

    objectName: "DiagnosticAccessiblePanel"

    color: ui.theme.backgroundPrimaryColor

    Component.onCompleted: {
        accessibleModel.init()
        accessibleModel.reload()
    }

    DiagnosticAccessibleModel {
        id: accessibleModel

        property var lastFocusedIndex: null

        onFocusedItem: function(index) {
            if (lastFocusedIndex) {
                view.collapseBranch(lastFocusedIndex)
            }

            view.expandToIndex(index)
            view.positionViewAtIndex(index, TableView.AlignVCenter)
            lastFocusedIndex = index
        }
    }

    Row {
        id: tools
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        height: 48
        spacing: 16

        FlatButton {
            anchors.verticalCenter: parent.verticalCenter
            text: "Refresh"
            onClicked: accessibleModel.reload()
        }

        CheckBox {
            anchors.verticalCenter: parent.verticalCenter
            text: "Auto refresh"
            checked: accessibleModel.isAutoRefresh
            onClicked: accessibleModel.isAutoRefresh = !accessibleModel.isAutoRefresh
        }
    }

    StyledTreeView {
        id: view
        anchors.top: tools.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        model: accessibleModel

        function collapseBranch(index) {
            while (index.valid) {
                view.collapse(view.rowAtIndex(index))
                index = view.model.parent(index)
            }
        }

        delegate: Rectangle {
            id: item

            required property int depth
            required property int row
            required property var itemData

            implicitWidth: view.width
            implicitHeight: 48

            color: item.itemData && item.itemData.state.focused === 1
                   ? ui.theme.accentColor
                   : (item.row % 2 === 0 ? root.color : ui.theme.backgroundSecondaryColor)

            function formatData(data) {
                var str = data.name + " [" + data.role + "]"
                if (data.children > 0) {
                    str += ", children: " + data.children
                }

                str += "\n" + JSON.stringify(data.state)

                return str;
            }

            StyledTextLabel {
                anchors.fill: parent
                anchors.leftMargin: item.depth * 16
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideNone
                text: item.itemData ? item.formatData(item.itemData) : ""
            }

            MouseArea {
                anchors.fill: parent
                onClicked: view.toggleExpanded(item.row)
            }
        }
    }
}
