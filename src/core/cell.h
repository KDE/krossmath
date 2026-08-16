/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QChar>
#include <QObject>
#include <variant>

namespace KrossMath
{
Q_NAMESPACE

enum class Op {
    Add,
    Sub,
    Mul,
    Div,
};

/// Not translated: these are mathematical signs. Screen readers get names from spokentext.h.
[[nodiscard]] inline QChar opChar(Op op)
{
    switch (op) {
    case Op::Add:
        return QLatin1Char('+');
    case Op::Sub:
        return QChar(0x2212); // MINUS SIGN
    case Op::Mul:
        return QChar(0x00D7); // MULTIPLICATION SIGN
    case Op::Div:
        return QChar(0x00F7); // DIVISION SIGN
    }
    return {};
}

struct NumberCell {
    int value = 0;
    bool given = true;
    friend bool operator==(const NumberCell &, const NumberCell &) = default;
};

struct OperatorCell {
    Op op = Op::Add;
    bool given = true;
    friend bool operator==(const OperatorCell &, const OperatorCell &) = default;
};

struct EqualsCell {
    friend bool operator==(const EqualsCell &, const EqualsCell &) = default;
};

struct Spacer {
    friend bool operator==(const Spacer &, const Spacer &) = default;
};

using Cell = std::variant<Spacer, NumberCell, OperatorCell, EqualsCell>;

/// Which alternative a Cell holds, for QML.
enum class CellKind {
    Spacer,
    Number,
    Operator,
    Equals,
};
Q_ENUM_NS(CellKind)

/// Not the variant's index(), which would silently break if it were reordered.
[[nodiscard]] inline CellKind cellKind(const Cell &cell)
{
    if (std::holds_alternative<NumberCell>(cell)) {
        return CellKind::Number;
    }
    if (std::holds_alternative<OperatorCell>(cell)) {
        return CellKind::Operator;
    }
    if (std::holds_alternative<EqualsCell>(cell)) {
        return CellKind::Equals;
    }
    return CellKind::Spacer;
}
}
