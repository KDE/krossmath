/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include "puzzle.h"
#include <KLocalizedString>
#include <QString>

namespace KrossMath
{

/// The drag key for tiles and blanks of @p kind.
[[nodiscard]] inline QString kindKey(Tile::Kind kind)
{
    return kind == Tile::Kind::Operator ? QStringLiteral("operator") : QStringLiteral("number");
}

/// A tile as a screen reader should say it; many skip the × and ÷ signs.
[[nodiscard]] inline QString spokenText(const Tile &tile)
{
    if (tile.kind == Tile::Kind::Number) {
        return QString::number(tile.number);
    }
    switch (tile.op) {
    case Op::Add:
        return i18nc("@info spoken name of the + sign", "plus");
    case Op::Sub:
        return i18nc("@info spoken name of the minus sign", "minus");
    case Op::Mul:
        return i18nc("@info spoken name of the multiplication sign", "times");
    case Op::Div:
        return i18nc("@info spoken name of the division sign", "divided by");
    }
    return {};
}

}
