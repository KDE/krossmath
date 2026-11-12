/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import org.kde.ki18n

Item {
    id: root

    required property BoardTheme theme
    required property int index
    required property int kind
    required property string text
    required property bool given
    required property bool filled
    required property bool error
    required property string description
    /// Which tiles this cell accepts (DropArea.keys format).
    required property string cellKey
    property bool current: false
    property bool hasKeyboard: false
    property bool playable: true
    /// Whether the keyboard was used last; hasKeyboard says where its keys go.
    property bool keyboardEngaged: false
    readonly property bool keyboardHere: root.keyboardEngaged && root.hasKeyboard
    /// Digits typed into this cell so far, shown dimmed.
    property string pendingEntry: ""
    readonly property bool typing: root.pendingEntry.length > 0
    readonly property string shownText: root.typing ? root.pendingEntry : root.text
    readonly property bool blank: !root.given
    readonly property bool spacer: root.kind === CellKind.Spacer
    readonly property bool symbol: root.kind === CellKind.Operator || root.kind === CellKind.Equals
    readonly property bool dropTarget: dropArea.containsDrag
    /// Full ring: the cell Enter would fill, or a drop target.
    readonly property bool ringed: (root.current && root.keyboardHere) || root.dropTarget
    /// Faint ring: the current cell while the keyboard is not in use here.
    readonly property bool faintlyRinged: root.current && !root.keyboardHere
    readonly property real fontScale: root.theme.fontScale

    signal activated(bool byPointer)
    signal dropped(int tileIndex, var drop)

    Accessible.role: root.blank ? Accessible.Button : Accessible.StaticText
    Accessible.ignored: root.spacer
    Accessible.name: root.typing
        // i18n: %1 is the cell's name, %2 the digits typed so far
        ? KI18n.i18nc("@info accessible name of a cell being typed into", "%1, typing %2", root.description, root.pendingEntry)
        : root.description
    // Qt Quick makes StaticText focusable by default.
    Accessible.focusable: root.blank && root.playable
    // The view holds the real focus, so tell screen readers which cell is current.
    Accessible.focused: root.current && root.hasKeyboard && root.playable
    Accessible.onPressAction: if (mouseArea.enabled) root.activated(false)

    TileFace {
        id: face

        objectName: "face"
        label: root.shownText
        labelColor: root.symbol && root.given ? root.palette.active.windowText : root.palette.active.text
        fontScale: root.fontScale
        bold: !root.blank
        labelOpacity: root.typing ? 0.5 : 1
        anchors.fill: parent
        anchors.margins: Math.round(root.width * 0.04)
        radius: Math.round(face.width * 0.12)
        visible: !root.spacer
        color: {
            if (root.symbol && root.given) {
                return "transparent";
            }
            return root.blank ? root.theme.cellColor : root.theme.givenColor;
        }
        border.width: {
            if (root.ringed) {
                return Math.max(2, Math.round(face.width * 0.06));
            }
            if (root.error) {
                return 1;
            }
            return root.faintlyRinged || mouseArea.containsMouse ? 1 : 0;
        }
        border.color: {
            if (root.error) {
                return root.theme.errorColor;
            }
            if (root.ringed) {
                return root.palette.active.highlight;
            }
            if (root.faintlyRinged) {
                return Qt.alpha(root.palette.active.highlight, 0.4);
            }
            return mouseArea.containsMouse ? root.theme.hoverColor : root.theme.cellColor;
        }

        // Not color alone, for players who cannot tell the error color apart.
        FittedLabel {
            objectName: "errorCue"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Math.round(face.width * 0.06)
            width: Math.round(face.width / 2)
            height: Math.round(face.height / 2)
            horizontalAlignment: Text.AlignRight
            visible: root.error
            text: "!"
            wanted: Math.round(face.height * 0.28 * root.fontScale)
            bold: true
            color: root.theme.errorColor
        }
    }

    MouseArea {
        id: mouseArea

        objectName: "mouseArea"
        anchors.fill: parent
        enabled: root.blank && root.playable
        hoverEnabled: true
        onClicked: root.activated(true)
    }

    DropArea {
        id: dropArea

        objectName: "dropArea"
        anchors.fill: parent
        enabled: root.blank && !root.filled
        keys: [root.cellKey]
        onDropped: drop => {
            // qmllint disable missing-property
            root.dropped(drop.source ? drop.source.index : -1, drop);
            // qmllint enable missing-property
        }
    }
}
