/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "solver.h"

#include "rules.h"
#include <QHash>
#include <array>

namespace KrossMath
{

namespace
{

constexpr int kOpCount = 4;
static_assert(static_cast<int>(Op::Div) + 1 == kOpCount, "opPool is indexed by Op — keep kOpCount at the enumerator count");

struct Work {
    const Puzzle &puzzle;
    int minValue;
    int maxValue;
    QList<int> numbers; // per cell; 0 = unset or not a number cell
    QList<std::optional<Op>> ops; // per cell; empty = unset or not an operator cell
    QList<int> blanks; // cell indices to fill, ascending
    QHash<int, int> numberPool; // value -> remaining count
    std::array<int, kOpCount> opPool{}; // per Op -> remaining count
    const std::function<bool()> &cancelled;
};

// Which slot of "a op b = c" is the unknown one.
enum class Unknown {
    A,
    B,
    Result,
};

// Solves "a op b = c" for @p unknown; the known values are given in a, b, c order.
std::optional<int> forcedNumber(int knownFirst, int knownSecond, Op op, Unknown unknown)
{
    switch (unknown) {
    case Unknown::A:
        switch (op) {
        case Op::Add:
            return Rules::apply(knownSecond, Op::Sub, knownFirst);
        case Op::Sub:
            return Rules::apply(knownSecond, Op::Add, knownFirst);
        case Op::Mul:
            return Rules::apply(knownSecond, Op::Div, knownFirst);
        case Op::Div:
            return Rules::apply(knownSecond, Op::Mul, knownFirst);
        }
        return std::nullopt;
    case Unknown::B:
        switch (op) {
        case Op::Add:
            return Rules::apply(knownSecond, Op::Sub, knownFirst);
        case Op::Sub:
            return Rules::apply(knownFirst, Op::Sub, knownSecond);
        case Op::Mul:
            return Rules::apply(knownSecond, Op::Div, knownFirst);
        case Op::Div:
            return Rules::apply(knownFirst, Op::Div, knownSecond);
        }
        return std::nullopt;
    case Unknown::Result:
        return Rules::apply(knownFirst, op, knownSecond);
    }
    return std::nullopt;
}

bool feasible(const Work &work)
{
    for (const Equation &eq : work.puzzle.equations) {
        const int a = work.numbers[eq.a()];
        const std::optional<Op> op = work.ops[eq.op()];
        const int b = work.numbers[eq.b()];
        const int c = work.numbers[eq.result()];
        const int unsetCount = (a == 0) + !op + (b == 0) + (c == 0);
        if (unsetCount == 0) {
            if (!Rules::holds(a, *op, b, c)) {
                return false;
            }
            continue;
        }
        if (unsetCount != 1) {
            continue;
        }
        if (!op) {
            bool anyFits = false;
            for (int i = 0; i < kOpCount && !anyFits; ++i) {
                anyFits = work.opPool[i] > 0 && Rules::holds(a, static_cast<Op>(i), b, c);
            }
            if (!anyFits) {
                return false;
            }
            continue;
        }
        std::optional<int> forced;
        if (a == 0) {
            forced = forcedNumber(b, c, *op, Unknown::A);
        } else if (b == 0) {
            forced = forcedNumber(a, c, *op, Unknown::B);
        } else {
            forced = forcedNumber(a, b, *op, Unknown::Result);
        }
        if (!forced || !Rules::inRange(*forced, work.minValue, work.maxValue) || work.numberPool.value(*forced, 0) <= 0) {
            return false;
        }
    }
    return true;
}

void countRecursive(Work &work, int blankPos, int cap, int &count)
{
    if (count >= cap) {
        return;
    }
    if (work.cancelled()) {
        return;
    }
    if (blankPos == work.blanks.size()) {
        ++count;
        return;
    }
    const int cellIndex = work.blanks[blankPos];
    if (std::holds_alternative<NumberCell>(work.puzzle.grid[cellIndex])) {
        const QList<int> values = work.numberPool.keys();
        for (int value : values) {
            if (work.numberPool[value] <= 0) {
                continue;
            }
            work.numbers[cellIndex] = value;
            --work.numberPool[value];
            if (feasible(work)) {
                countRecursive(work, blankPos + 1, cap, count);
            }
            ++work.numberPool[value];
            work.numbers[cellIndex] = 0;
        }
    } else {
        for (int i = 0; i < kOpCount; ++i) {
            if (work.opPool[i] <= 0) {
                continue;
            }
            work.ops[cellIndex] = static_cast<Op>(i);
            --work.opPool[i];
            if (feasible(work)) {
                countRecursive(work, blankPos + 1, cap, count);
            }
            ++work.opPool[i];
            work.ops[cellIndex] = std::nullopt;
        }
    }
}

}

int countSolutions(const Puzzle &puzzle, int cap, const std::function<bool()> &cancelled)
{
    const DifficultyParams params = paramsFor(puzzle.difficulty);
    Work work{.puzzle = puzzle,
              .minValue = params.minValue,
              .maxValue = params.maxValue,
              .numbers = QList<int>(puzzle.grid.size(), 0),
              .ops = QList<std::optional<Op>>(puzzle.grid.size(), std::nullopt),
              .blanks = {},
              .numberPool = {},
              .cancelled = cancelled};
    for (int i = 0; i < puzzle.grid.size(); ++i) {
        const Cell &cell = puzzle.grid[i];
        if (blankTile(cell)) {
            work.blanks.append(i);
        } else if (const auto *n = std::get_if<NumberCell>(&cell)) {
            work.numbers[i] = n->value;
        } else if (const auto *o = std::get_if<OperatorCell>(&cell)) {
            work.ops[i] = o->op;
        }
    }
    for (const Tile &tile : puzzle.pool) {
        if (tile.kind == Tile::Kind::Number) {
            ++work.numberPool[tile.number];
        } else {
            ++work.opPool[static_cast<int>(tile.op)];
        }
    }
    int count = 0;
    if (feasible(work)) {
        countRecursive(work, 0, cap, count);
    }
    return count;
}

}
