/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n

Rectangle {
    id: root

    readonly property GameSession session: root.controller.session
    required property BoardController controller
    required property BoardTheme theme
    readonly property bool paused: root.session ? root.session.state === GameSession.Paused : false
    readonly property bool generating: root.session ? root.session.state === GameSession.Generating : false
    readonly property bool playable: root.session ? root.session.state === GameSession.Running : false
    /// Not activeFocus, which is false while the window is inactive.
    readonly property bool poolFocused: root.controller.focusArea === BoardController.Pool
    readonly property bool boardFocused: root.controller.focusArea === BoardController.Board
    readonly property real shortSide: Math.min(root.width, root.height)

    /// Gives active focus to the view the keyboard was last in.
    function focusKeyboardArea() {
        if (root.poolFocused) {
            pool.forceActiveFocus();
        } else {
            boardView.forceActiveFocus();
        }
    }

    color: root.palette.active.window
    onPausedChanged: {
        if (!root.paused) {
            // Hidden views lose active focus.
            root.focusKeyboardArea();
        }
    }

    Column {
        id: layout

        anchors.fill: parent
        anchors.margins: Math.round(root.shortSide * 0.03)
        spacing: Math.round(root.shortSide * 0.03)

        BoardView {
            id: boardView

            objectName: "boardView"
            width: layout.width
            height: Math.max(0, layout.height - pool.height - layout.spacing)
            focus: root.boardFocused
            hasKeyboard: root.boardFocused
            playable: root.playable
            controller: root.controller
            theme: root.theme
            visible: !root.paused
        }

        TilePool {
            id: pool

            objectName: "tilePool"
            width: layout.width
            tileSize: Math.max(Math.round(32 * root.theme.fontScale), Math.round(root.shortSide * 0.1))
            focus: root.poolFocused
            hasKeyboard: root.poolFocused
            boardHasKeyboard: root.boardFocused
            playable: root.playable
            controller: root.controller
            theme: root.theme
            dragOverlay: dragOverlay
            visible: !root.paused
        }
    }

    // Drag proxies live here: above the board, below the cover.
    Item {
        id: dragOverlay

        objectName: "dragOverlay"
        anchors.fill: parent
    }

    // Hide the puzzle, not just dim it: a dimmed board can still be read.
    Rectangle {
        objectName: "boardCover"
        anchors.fill: parent
        visible: root.paused || root.generating
        color: root.palette.active.window

        // The board is hidden without moving the focus, so tell screen readers whenever this changes.
        readonly property string spoken: root.paused
            ? KI18n.i18nc("@info spoken over the hidden board", "The board is hidden while the game is paused.")
            : root.generating ? KI18n.i18nc("@info spoken over the hidden board", "The board is hidden while a new puzzle is being generated.") : ""
        onSpokenChanged: if (spoken) Accessible.announce(spoken)

        Accessible.role: Accessible.StaticText
        Accessible.name: spoken

        Text {
            objectName: "coverText"
            anchors.centerIn: parent
            width: Math.round(parent.width * 0.9)
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            text: root.paused
                ? KI18n.i18nc("@info shown over the hidden board", "Paused")
                : KI18n.i18nc("@info shown over the hidden board", "Generating a puzzle…")
            font.pixelSize: Math.round(root.shortSide * 0.07 * root.theme.fontScale)
            color: root.palette.active.windowText
        }
    }
}
