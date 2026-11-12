/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

/// Text at the wanted size, shrunk only when it would not fit its box.
/// Supports top or vertically centred alignment only.
Text {
    id: root

    required property int wanted
    /// Not font.bold, to avoid a binding loop.
    property bool bold: false
    // The height the glyphs need at the wanted size.
    readonly property real inkHeight: {
        const glyphs = ink.tightBoundingRect;
        const top = line.ascent + glyphs.y;
        if (root.verticalAlignment === Text.AlignVCenter) {
            const middle = (line.ascent + line.descent) / 2;
            return 2 * Math.max(middle - top, top + glyphs.height - middle);
        }
        return top + glyphs.height;
    }

    fontSizeMode: Text.HorizontalFit
    font.pixelSize: root.inkHeight > root.height ? Math.floor(root.wanted * root.height / root.inkHeight) : root.wanted
    font.bold: root.bold

    TextMetrics {
        id: ink

        font.pixelSize: root.wanted
        font.bold: root.bold
        text: root.text
    }
    FontMetrics {
        id: line

        font: ink.font
    }
}
