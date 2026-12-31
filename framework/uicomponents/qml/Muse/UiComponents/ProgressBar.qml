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
import Muse.GraphicalEffects

FocusScope {
    id: root

    property real from: 0.0
    property real to: 1.0
    property real value: 0.0

    property alias progressStatus: progressStatusLabel.text

    property alias navigation: navCtrl

    function ensureActiveFocus() {
        if (!root.activeFocus) {
            root.forceActiveFocus()
        }
    }

    NavigationControl {
        id: navCtrl

        name: root.objectName != "" ? root.objectName : "ProgressBar"
        enabled: root.enabled && root.visible
        order: 1000

        accessible.role: MUAccessible.Range
        accessible.name: Boolean(root.progressStatus) ? root.progressStatus : qsTrc("ui", "Progress")
        accessible.visualItem: root

        accessible.value: {
            var range = root.to - root.from
            if (range <= 0) {
                return 0
            }

            var current = Math.trunc(((root.value - root.from) * 100) / range) // to percent
            return Math.max(0, Math.min(100, current - (current % 10)))
        }
        accessible.minimumValue: 0
        accessible.maximumValue: 100
        accessible.stepSize: 1

        onActiveChanged: {
            if (navCtrl.active) {
                root.ensureActiveFocus()
            }
        }
    }

    Rectangle {
        id: backgroundRect

        anchors.fill: parent

        color: ui.theme.backgroundSecondaryColor

        NavigationFocusBorder { navigationCtrl: navCtrl }

        radius: 3
        border.color: ui.theme.strokeColor
        border.width: Math.max(ui.theme.borderWidth, 1)

        Item {
            anchors.fill: parent
            anchors.margins: backgroundRect.border.width

            layer.enabled: ui.isEffectsAllowed
            layer.effect: RoundedCornersEffect {
                radius: backgroundRect.radius - anchors.margins
            }

            Rectangle {
                id: progressRect

                anchors.top: parent.top
                anchors.left: parent.left
                anchors.bottom: parent.bottom

                width: parent.width * Math.min(root.value / root.to, 1)

                color: ui.theme.accentColor
            }
        }

        StyledTextLabel {
            id: progressStatusLabel

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter

            horizontalAlignment: Text.AlignHCenter
        }
    }
}
