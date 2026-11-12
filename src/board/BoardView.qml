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
    readonly property BoardModel board: root.controller.board
    readonly property int columns: root.board.gridColumns
    readonly property int rows: root.board.gridRows
    readonly property real cellSize: root.columns > 0 && root.rows > 0 ? Math.floor(Math.min(root.width / root.columns, root.height / root.rows)) : 0
    property bool hasKeyboard: false
    property bool playable: true
    readonly property bool keyboardEngaged: root.controller.keyboardEngaged

    // Not Table: Qt Quick has no table interface for plain items, so cells name their row and column.
    Accessible.role: Accessible.Grouping
    Accessible.name: KI18n.i18nc("@label accessible name", "Puzzle board")
    Keys.onPressed: event => {
        event.accepted = root.controller.handleKey(event.key, event.modifiers);
    }

    Grid {
        id: grid

        anchors.centerIn: parent
        columns: root.columns
        spacing: 0

        Repeater {
            objectName: "cells"
            model: root.board

            delegate: CellDelegate {
                id: cell

                width: root.cellSize
                height: root.cellSize
                theme: root.theme
                current: root.controller.currentCell === cell.index
                pendingEntry: root.controller.currentCell === cell.index ? root.controller.digitBuffer : ""
                hasKeyboard: root.hasKeyboard
                keyboardEngaged: root.keyboardEngaged
                playable: root.playable
                onActivated: byPointer => {
                    if (byPointer) {
                        root.controller.notePointerUse();
                    }
                    root.controller.focusArea = BoardController.Board;
                    root.forceActiveFocus();
                    root.controller.activateCell(cell.index);
                }
                // A refused drop stays unaccepted, so the tile flies back.
                onDropped: (tileIndex, drop) => {
                    if (root.controller.dropTile(cell.index, tileIndex)) {
                        drop.accept();
                    }
                }
            }
        }
    }
}
