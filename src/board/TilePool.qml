/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.ki18n

FocusScope {
    id: root

    required property BoardController controller
    required property BoardTheme theme
    /// Where drag proxies are shown; the Flow would lay them out again.
    property Item dragOverlay: null
    readonly property PoolModel pool: root.controller.pool
    property real tileSize: 48
    property bool hasKeyboard: false
    property bool boardHasKeyboard: false
    property bool playable: true
    readonly property bool keyboardEngaged: root.controller.keyboardEngaged

    implicitHeight: flow.implicitHeight
    Accessible.role: Accessible.List
    Accessible.name: KI18n.i18nc("@label accessible name", "Tile pool")
    Keys.onPressed: event => {
        event.accepted = root.controller.handleKey(event.key, event.modifiers);
    }

    Flow {
        id: flow

        width: root.width
        spacing: Math.round(root.tileSize * 0.08)

        Repeater {
            objectName: "tiles"
            model: root.pool

            delegate: TileDelegate {
                id: tile

                width: root.tileSize
                height: root.tileSize
                theme: root.theme
                dragOverlay: root.dragOverlay
                selected: root.controller.selectedTile === tile.index
                hasKeyboard: root.hasKeyboard
                boardHasKeyboard: root.boardHasKeyboard
                keyboardEngaged: root.keyboardEngaged
                viewFocused: root.controller.viewFocused
                playable: root.playable
                onDragStarted: {
                    root.controller.notePointerUse();
                }
                onActivated: byPointer => {
                    // A click does not move the keyboard into the pool.
                    if (byPointer) {
                        root.controller.notePointerUse();
                    }
                    root.controller.selectTile(tile.index);
                }
            }
        }
    }
}
