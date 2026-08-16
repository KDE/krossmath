/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include "difficulty.h"
#include "equation.h"
#include <QList>
#include <QString>
#include <optional>

namespace KrossMath
{

/// A pool tile. Use fromNumber() or fromOp(), so the unused field keeps its default.
struct Tile {
    enum class Kind {
        Number,
        Operator,
    };
    Kind kind = Kind::Number;
    int number = 0;
    Op op = Op::Add;

    [[nodiscard]] static constexpr Tile fromNumber(int value)
    {
        return Tile{.kind = Kind::Number, .number = value};
    }
    [[nodiscard]] static constexpr Tile fromOp(Op op)
    {
        return Tile{.kind = Kind::Operator, .op = op};
    }

    [[nodiscard]] QString text() const
    {
        return kind == Kind::Number ? QString::number(number) : QString(opChar(op));
    }

    friend bool operator==(const Tile &, const Tile &) = default;
};

/// The tile a blank cell expects; empty for any other cell.
[[nodiscard]] inline std::optional<Tile> blankTile(const Cell &cell)
{
    if (const auto *n = std::get_if<NumberCell>(&cell); n && !n->given) {
        return Tile::fromNumber(n->value);
    }
    if (const auto *o = std::get_if<OperatorCell>(&cell); o && !o->given) {
        return Tile::fromOp(o->op);
    }
    return std::nullopt;
}

/// `grid` holds the solution; cells with given == false are the blanks.
/// `pool` holds one tile per blank.
struct Puzzle {
    int width = 0;
    int height = 0;
    QList<Cell> grid;
    QList<Equation> equations;
    QList<Tile> pool;
    Difficulty difficulty = Difficulty::Easy;

    [[nodiscard]] bool isValid() const;
    friend bool operator==(const Puzzle &, const Puzzle &) = default;
};

}
