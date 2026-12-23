/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "layouts.h"

namespace KrossMath
{

namespace
{

constexpr int kSide = 5;

void wireEquation(Layout &layout, const std::array<int, 5> &cells)
{
    const Equation eq{.cells = cells};
    layout.skeleton[eq.a()] = NumberCell{.value = 0, .given = true};
    layout.skeleton[eq.op()] = OperatorCell{.op = Op::Add, .given = true};
    layout.skeleton[eq.b()] = NumberCell{.value = 0, .given = true};
    layout.skeleton[eq.equalsSign()] = EqualsCell{};
    layout.skeleton[eq.result()] = NumberCell{.value = 0, .given = true};
    layout.equations.append(eq);
}

}

Layout layoutFor(Difficulty difficulty)
{
    Layout layout;
    layout.width = kSide;
    layout.height = kSide;
    layout.skeleton = QList<Cell>(static_cast<qsizetype>(kSide) * kSide, Cell(Spacer{}));
    switch (difficulty) {
    case Difficulty::Easy:
        wireEquation(layout, {0, 1, 2, 3, 4});
        wireEquation(layout, {2, 7, 12, 17, 22});
        break;
    case Difficulty::Medium:
        wireEquation(layout, {0, 1, 2, 3, 4});
        wireEquation(layout, {0, 5, 10, 15, 20});
        wireEquation(layout, {2, 7, 12, 17, 22});
        wireEquation(layout, {10, 11, 12, 13, 14});
        break;
    case Difficulty::Hard:
    case Difficulty::VeryHard:
        wireEquation(layout, {0, 1, 2, 3, 4});
        wireEquation(layout, {0, 5, 10, 15, 20});
        wireEquation(layout, {2, 7, 12, 17, 22});
        wireEquation(layout, {10, 11, 12, 13, 14});
        wireEquation(layout, {20, 21, 22, 23, 24});
        wireEquation(layout, {4, 9, 14, 19, 24});
        break;
    }
    return layout;
}

}
