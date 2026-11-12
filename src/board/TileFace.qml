/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

/// The face and label shared by cells, tiles and the drag proxy.
Rectangle {
    id: root

    required property string label
    required property color labelColor
    required property real fontScale
    property bool bold: true
    property real labelOpacity: 1

    // Not Text.Fit, which shrinks even single digits at larger font sizes.
    FittedLabel {
        objectName: "label"
        anchors.fill: parent
        anchors.margins: Math.round(root.width * 0.05)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: root.label
        opacity: root.labelOpacity
        wanted: Math.round(root.height * (root.label.length > 1 ? 0.42 : 0.52) * root.fontScale)
        bold: root.bold
        color: root.labelColor
    }
}
