/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "puzzle.h"

#include "rules.h"
#include <algorithm>
#include <tuple>

namespace KrossMath
{

bool Puzzle::isValid() const
{
    if (width <= 0 || height <= 0 || grid.size() != static_cast<qint64>(width) * height) {
        return false;
    }
    if (equations.isEmpty()) {
        return false;
    }
    // A puzzle has at least one blank.
    if (pool.isEmpty()) {
        return false;
    }
    // Within the level, so checking the equations cannot overflow.
    const DifficultyParams params = paramsFor(difficulty);
    if (std::ranges::any_of(grid, [&params](const Cell &cell) {
            const auto *n = std::get_if<NumberCell>(&cell);
            return n && !Rules::inRange(n->value, params.minValue, params.maxValue);
        })) {
        return false;
    }
    for (const Equation &eq : equations) {
        if (std::ranges::any_of(eq.cells, [this](int i) {
                return i < 0 || i >= grid.size();
            })) {
            return false;
        }
        const auto *a = std::get_if<NumberCell>(&grid[eq.a()]);
        const auto *op = std::get_if<OperatorCell>(&grid[eq.op()]);
        const auto *b = std::get_if<NumberCell>(&grid[eq.b()]);
        const bool eqSign = std::holds_alternative<EqualsCell>(grid[eq.equalsSign()]);
        const auto *c = std::get_if<NumberCell>(&grid[eq.result()]);
        if (!a || !op || !b || !eqSign || !c) {
            return false;
        }
        if (!Rules::holds(a->value, op->op, b->value, c->value)) {
            return false;
        }
    }
    // The pool must hold exactly the blank values.
    QList<Tile> expected;
    for (const Cell &cell : grid) {
        if (const auto tile = blankTile(cell)) {
            expected.append(*tile);
        }
    }
    if (expected.size() != pool.size()) {
        return false;
    }
    QList<Tile> sortedPool = pool;
    const auto tileLess = [](const Tile &lhs, const Tile &rhs) {
        return std::tuple(lhs.kind, lhs.number, lhs.op) < std::tuple(rhs.kind, rhs.number, rhs.op);
    };
    std::ranges::sort(expected, tileLess);
    std::ranges::sort(sortedPool, tileLess);
    return expected == sortedPool;
}

}
