/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzle.h"
#include <QList>

namespace KrossMath
{

/// A saved game: the whole puzzle and the tiles placed on it.
struct SessionState {
    Puzzle puzzle;
    struct Placement {
        int cellIndex = -1;
        int tileIndex = -1;
        friend bool operator==(const Placement &, const Placement &) = default;
    };
    QList<Placement> placements;
    int elapsedSeconds = 0;
    int hints = 0;
    int errors = 0;
    /// False once the puzzle has been restarted or its placed tiles were checked.
    bool scoreEligible = true;
    /// Whether wrong tiles were highlighted when the game was saved.
    bool errorCheck = true;
    friend bool operator==(const SessionState &, const SessionState &) = default;
};

}
