/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include "difficulty.h"
#include "equation.h"
#include <QList>

namespace KrossMath
{

/// A board without values. Equations are ordered so a result is never set before its operands.
struct Layout {
    int width = 0;
    int height = 0;
    QList<Cell> skeleton;
    QList<Equation> equations;
};

[[nodiscard]] Layout layoutFor(Difficulty difficulty);

}
