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

import Muse.UiComponents

FlatButton {
    id: root

    property bool isScrollUp: false
    property Flickable view: null

    visible: enabled && (isScrollUp ? !view.atYBeginning : !view.atYEnd)

    mouseArea.onContainsMouseChanged: {
        if (!mouseArea.containsMouse) {
            scrollTimer.stop()
            return
        }

        if (scrollTimer.running) {
            return
        }

        scrollTimer.isScrollUp = root.isScrollUp
        scrollTimer.start()
    }

    backgroundItem: Rectangle {
        id: background

        color: ui.theme.backgroundPrimaryColor
        opacity: ui.theme.buttonOpacityNormal

        NavigationFocusBorder {
            navigationCtrl: root.navigation
            drawOutsideParent: !root.drawFocusBorderInsideRect
        }

        states: [
            State {
                name: "HOVERED"
                when: root.mouseArea.containsMouse && !root.mouseArea.pressed

                PropertyChanges {
                    target: background
                    opacity: ui.theme.buttonOpacityHover
                }
            }
        ]
    }

    Timer {
        id: scrollTimer

        property bool isScrollUp: false
        readonly property int scrollStep: 10

        repeat: true
        running: false
        interval: 20
        onTriggered: {
            if (isScrollUp) {
                root.view.contentY = Math.max(root.view.contentY - scrollStep, root.view.originY)
            } else {
                root.view.contentY = Math.min(root.view.contentY + scrollStep,
                                              root.view.originY + root.view.contentHeight - root.view.height)
            }
        }
    }
}
