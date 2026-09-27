/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "generator.h"

#include "krossmath_debug.h"
#include "layouts.h"
#include "rules.h"
#include "solver.h"
#include <QRandomGenerator>
#include <algorithm>
#include <utility>

namespace KrossMath
{

namespace
{

constexpr int kMaxBoardAttempts = 100;
constexpr int kMaxFillAttempts = 20000;
constexpr int kMaxDigAttempts = 50;
constexpr int kTriesPerEquation = 60;

// Not std::shuffle, whose order differs between implementations: the tests
// rely on a seed giving the same puzzle everywhere.
template<typename T>
void shuffle(QList<T> &values, QRandomGenerator &rng)
{
    for (int i = values.size() - 1; i > 0; --i) {
        values.swapItemsAt(i, rng.bounded(i + 1));
    }
}

int numberAt(const QList<Cell> &grid, int index)
{
    return std::get<NumberCell>(grid[index]).value; // 0 while unset
}

void setNumber(QList<Cell> &grid, int index, int value)
{
    grid[index] = NumberCell{.value = value, .given = true};
}

// The allowed operators in random order, weighted by their count in @p bag.
QList<Op> weightedOrder(QList<Op> &bag, QRandomGenerator &rng)
{
    shuffle(bag, rng);
    QList<Op> order;
    for (const Op op : std::as_const(bag)) {
        if (!order.contains(op)) {
            order.append(op);
        }
    }
    return order;
}

// a x 1 = a / 1, so either operator tile would fit.
bool wouldBeAmbiguousOperator(Op op, int b)
{
    return (op == Op::Mul || op == Op::Div) && b == 1;
}

std::optional<int> drawIn(QRandomGenerator &rng, int lo, int hi)
{
    if (hi < lo) {
        return std::nullopt;
    }
    return rng.bounded(lo, hi + 1);
}

// Draws operands that work for @p op; @p a and @p b are 0 when not yet fixed.
std::optional<std::pair<int, int>> conditionedOperands(Op op, int a, int b, const DifficultyParams &params, QRandomGenerator &rng)
{
    const int lo = params.minValue;
    const int hi = params.maxValue;
    if (a != 0 && b != 0) {
        return wouldBeAmbiguousOperator(op, b) ? std::nullopt : std::optional{std::pair{a, b}};
    }
    switch (op) {
    case Op::Add:
        if (a == 0 && b == 0) {
            const auto first = drawIn(rng, lo, hi - lo);
            if (!first) {
                return std::nullopt;
            }
            const auto second = drawIn(rng, lo, hi - *first);
            return second ? std::optional{std::pair{*first, *second}} : std::nullopt;
        }
        if (a == 0) {
            const auto first = drawIn(rng, lo, hi - b);
            return first ? std::optional{std::pair{*first, b}} : std::nullopt;
        }
        {
            const auto second = drawIn(rng, lo, hi - a);
            return second ? std::optional{std::pair{a, *second}} : std::nullopt;
        }
    case Op::Sub:
        if (a == 0 && b == 0) {
            const auto first = drawIn(rng, 2 * lo, hi);
            if (!first) {
                return std::nullopt;
            }
            const auto second = drawIn(rng, lo, *first - lo);
            return second ? std::optional{std::pair{*first, *second}} : std::nullopt;
        }
        if (a == 0) {
            const auto first = drawIn(rng, b + lo, hi);
            return first ? std::optional{std::pair{*first, b}} : std::nullopt;
        }
        {
            const auto second = drawIn(rng, lo, a - lo);
            return second ? std::optional{std::pair{a, *second}} : std::nullopt;
        }
    case Op::Mul:
        if (a == 0 && b == 0) {
            const auto first = drawIn(rng, 2, hi / 2);
            if (!first) {
                return std::nullopt;
            }
            const auto second = drawIn(rng, 2, hi / *first);
            return second ? std::optional{std::pair{*first, *second}} : std::nullopt;
        }
        if (a == 0) {
            if (b < 2) {
                return std::nullopt;
            }
            const auto first = drawIn(rng, 2, hi / b);
            return first ? std::optional{std::pair{*first, b}} : std::nullopt;
        }
        {
            const auto second = drawIn(rng, 2, hi / a);
            return second ? std::optional{std::pair{a, *second}} : std::nullopt;
        }
    case Op::Div:
        if (a == 0 && b == 0) {
            const auto divisor = drawIn(rng, 2, hi);
            if (!divisor) {
                return std::nullopt;
            }
            const auto quotient = drawIn(rng, lo, hi / *divisor);
            return quotient ? std::optional{std::pair{*quotient * *divisor, *divisor}} : std::nullopt;
        }
        if (a == 0) {
            if (b < 2) {
                return std::nullopt;
            }
            const auto quotient = drawIn(rng, lo, hi / b);
            return quotient ? std::optional{std::pair{*quotient * b, b}} : std::nullopt;
        }
        {
            QList<int> divisors;
            for (int candidate = 2; candidate <= a; ++candidate) {
                if (a % candidate == 0 && a / candidate >= lo) {
                    divisors.append(candidate);
                }
            }
            if (divisors.isEmpty()) {
                return std::nullopt;
            }
            return std::optional{std::pair{a, divisors.at(*drawIn(rng, 0, divisors.size() - 1))}};
        }
    }
    return std::nullopt;
}

bool fillEquation(QList<Cell> &grid, const Equation &eq, const DifficultyParams &params, QRandomGenerator &rng)
{
    QList<Op> ops = params.allowedOps;
    shuffle(ops, rng);
    const int a = numberAt(grid, eq.a());
    const int b = numberAt(grid, eq.b());
    const int c = numberAt(grid, eq.result());
    const int unsetCount = (a == 0) + (b == 0) + (c == 0);

    if (unsetCount == 0) {
        for (Op op : std::as_const(ops)) {
            if (!wouldBeAmbiguousOperator(op, b) && Rules::holds(a, op, b, c)) {
                grid[eq.op()] = OperatorCell{.op = op, .given = true};
                return true;
            }
        }
        return false;
    }
    QList<Op> bag;
    for (int i = 0; i < params.allowedOps.size(); ++i) {
        for (int n = 0; n < params.opWeights.at(i); ++n) {
            bag.append(params.allowedOps.at(i));
        }
    }
    for (int attempt = 0; attempt < kTriesPerEquation; ++attempt) {
        const QList<Op> order = weightedOrder(bag, rng);
        for (Op op : order) {
            const auto operands = conditionedOperands(op, a, b, params, rng);
            if (!operands.has_value()) {
                continue;
            }
            const auto rc = Rules::apply(operands->first, op, operands->second);
            if (rc.has_value() && Rules::inRange(*rc, params.minValue, params.maxValue)) {
                setNumber(grid, eq.a(), operands->first);
                setNumber(grid, eq.b(), operands->second);
                setNumber(grid, eq.result(), *rc);
                grid[eq.op()] = OperatorCell{.op = op, .given = true};
                return true;
            }
        }
    }
    return false;
}

// Every allowed x and / must appear, plus at least one + or -.
bool carriesEveryPromisedKind(const QList<Cell> &grid, const DifficultyParams &params)
{
    const bool promisesMul = params.allowedOps.contains(Op::Mul);
    const bool promisesDiv = params.allowedOps.contains(Op::Div);
    if (!promisesMul && !promisesDiv) {
        return true;
    }
    bool mul = false;
    bool div = false;
    bool additive = false;
    for (const Cell &cell : grid) {
        if (const auto *op = std::get_if<OperatorCell>(&cell)) {
            mul = mul || op->op == Op::Mul;
            div = div || op->op == Op::Div;
            additive = additive || op->op == Op::Add || op->op == Op::Sub;
        }
    }
    return (!promisesMul || mul) && (!promisesDiv || div) && additive;
}

std::optional<Puzzle> dig(const QList<Cell> &solved, const Layout &layout, Difficulty difficulty, QRandomGenerator &rng, const std::function<bool()> &cancelled)
{
    const DifficultyParams params = paramsFor(difficulty);
    QList<int> numberCells;
    QList<int> operatorCells;
    for (int i = 0; i < solved.size(); ++i) {
        if (std::holds_alternative<NumberCell>(solved[i])) {
            numberCells.append(i);
        } else if (std::holds_alternative<OperatorCell>(solved[i])) {
            operatorCells.append(i);
        }
    }
    for (int attempt = 0; attempt < kMaxDigAttempts; ++attempt) {
        if (cancelled()) {
            return std::nullopt;
        }
        Puzzle candidate;
        candidate.width = layout.width;
        candidate.height = layout.height;
        candidate.difficulty = difficulty;
        candidate.equations = layout.equations;
        candidate.grid = solved;

        const int blankNumbers = *drawIn(rng, params.blankNumbersMin, params.blankNumbersMax);
        const int blankOps = *drawIn(rng, params.blankOpsMin, params.blankOpsMax);
        shuffle(numberCells, rng);
        shuffle(operatorCells, rng);
        const auto blankOut = [&candidate](int cellIndex) {
            Cell &cell = candidate.grid[cellIndex];
            if (auto *n = std::get_if<NumberCell>(&cell)) {
                n->given = false;
            } else if (auto *o = std::get_if<OperatorCell>(&cell)) {
                o->given = false;
            }
            candidate.pool.append(*blankTile(cell));
        };
        for (int i = 0; i < blankNumbers; ++i) {
            blankOut(numberCells[i]);
        }
        for (int i = 0; i < blankOps; ++i) {
            blankOut(operatorCells[i]);
        }
        shuffle(candidate.pool, rng);
        if (countSolutions(candidate, 2, cancelled) == 1) {
            // A cancelled search can stop at one solution.
            if (cancelled()) {
                return std::nullopt;
            }
            return candidate;
        }
    }
    return std::nullopt;
}

}

std::optional<Puzzle> generate(Difficulty difficulty, quint32 seed, const std::function<bool()> &cancelled)
{
    const Layout layout = layoutFor(difficulty);
    const DifficultyParams params = paramsFor(difficulty);
    QRandomGenerator rng(seed);

    for (int board = 0; board < kMaxBoardAttempts; ++board) {
        QList<Cell> grid;
        bool filled = false;
        for (int attempt = 0; attempt < kMaxFillAttempts; ++attempt) {
            if (cancelled()) {
                return std::nullopt;
            }
            grid = layout.skeleton;
            const bool everyEquationFilled = std::ranges::all_of(layout.equations, [&](const Equation &eq) {
                return fillEquation(grid, eq, params, rng);
            });
            // Checked before digging, which is the expensive part.
            if (everyEquationFilled && carriesEveryPromisedKind(grid, params)) {
                filled = true;
                break;
            }
        }
        if (!filled) {
            return std::nullopt;
        }
        if (auto puzzle = dig(grid, layout, difficulty, rng, cancelled)) {
            if (!puzzle->isValid()) {
                qCWarning(KROSSMATH_LOG) << "Generated an invalid puzzle";
                return std::nullopt;
            }
            return puzzle;
        }
    }
    return std::nullopt;
}

}
