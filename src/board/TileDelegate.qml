/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

Item {
    id: root

    required property BoardTheme theme
    required property int index
    required property string text
    required property bool used
    required property string description
    /// Which cells take this tile (DropArea.keys format).
    required property string tileKey
    property bool selected: false
    property bool hasKeyboard: false
    property bool boardHasKeyboard: false
    property bool keyboardEngaged: false
    property bool viewFocused: true
    property bool playable: true
    /// Where the drag proxy is shown.
    property Item dragOverlay: null
    readonly property real fontScale: root.theme.fontScale

    signal activated(bool byPointer)
    signal dragStarted

    /// This tile's position in the overlay.
    function home() {
        return root.mapToItem(root.dragOverlay, 0, 0);
    }

    enabled: !root.used && root.playable
    opacity: root.used ? 0.35 : 1
    Accessible.role: Accessible.Button
    Accessible.name: root.description
    // The selected tile is the pool's cursor; delegates never take focus themselves.
    Accessible.focused: root.selected && root.hasKeyboard
    // A disabled item still gets the press action.
    Accessible.onPressAction: if (root.enabled) root.activated(false)

    // The selection ring fades while the keyboard is on the board or the focus is outside the game.
    TileFace {
        id: face

        objectName: "face"
        label: root.text
        labelColor: root.palette.active.buttonText
        fontScale: root.fontScale
        anchors.fill: parent
        anchors.margins: Math.round(root.width * 0.06)
        radius: Math.round(face.width * 0.16)
        color: root.theme.tileColor
        border.width: root.selected ? Math.max(2, Math.round(face.width * 0.08)) : (mouseArea.containsMouse ? 1 : 0)
        border.color: {
            if (!root.selected && mouseArea.containsMouse) {
                return root.theme.hoverColor;
            }
            return (root.boardHasKeyboard && root.keyboardEngaged) || !root.viewFocused ? Qt.alpha(root.palette.active.highlight, 0.4) : root.palette.active.highlight;
        }
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.activated(true)
    }

    DragHandler {
        id: dragHandler

        enabled: root.dragOverlay !== null
        target: proxy
        onActiveChanged: {
            if (dragHandler.active) {
                returnAnimation.stop();
                const origin = root.home();
                proxy.x = origin.x;
                proxy.y = origin.y;
                proxy.Drag.active = true;
                root.dragStarted();
            } else {
                // drop() also clears Drag.active.
                const landed = proxy.Drag.drop() !== Qt.IgnoreAction;
                if (!landed) {
                    const origin = root.home();
                    returnAnimation.toX = origin.x;
                    returnAnimation.toY = origin.y;
                    returnAnimation.restart();
                }
            }
        }
    }

    // The drag preview, shown in the overlay.
    TileFace {
        id: proxy

        objectName: "proxy"
        label: root.text
        labelColor: root.palette.active.buttonText
        fontScale: root.fontScale

        /// Nothing under the proxy accepts the tile.
        readonly property bool refused: dragHandler.active && proxy.Drag.target === null

        parent: root.dragOverlay
        visible: dragHandler.active || returnAnimation.running
        width: root.width
        height: root.height
        radius: face.radius
        color: face.color
        opacity: proxy.refused ? 0.45 : 0.85
        Drag.source: root
        Drag.keys: [root.tileKey]
        Drag.hotSpot.x: proxy.width / 2
        Drag.hotSpot.y: proxy.height / 2

        Text {
            id: refusalCue

            objectName: "refusalCue"
            anchors.fill: parent
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            fontSizeMode: Text.HorizontalFit
            visible: proxy.refused
            text: "⊘" // U+2298 CIRCLED DIVISION SLASH
            font.pixelSize: Math.round(proxy.height * 0.55 * root.fontScale)
            color: root.theme.errorColor
        }
    }

    ParallelAnimation {
        id: returnAnimation

        objectName: "returnAnimation"

        property real toX: 0
        property real toY: 0
        readonly property int step: Math.round(150 * root.theme.animationFactor)

        NumberAnimation {
            objectName: "returnX"
            target: proxy
            property: "x"
            to: returnAnimation.toX
            duration: returnAnimation.step
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            objectName: "returnY"
            target: proxy
            property: "y"
            to: returnAnimation.toY
            duration: returnAnimation.step
            easing.type: Easing.OutCubic
        }
    }
}
