/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include <optional>

namespace KrossMath::Rules
{

/// Empty when the result is below 1 or the division is not exact.
[[nodiscard]] constexpr std::optional<int> apply(int a, Op op, int b)
{
    switch (op) {
    case Op::Add:
        return a + b;
    case Op::Sub:
        return a - b >= 1 ? std::optional<int>(a - b) : std::nullopt;
    case Op::Mul:
        return a * b;
    case Op::Div:
        return b != 0 && a % b == 0 && a / b >= 1 ? std::optional<int>(a / b) : std::nullopt;
    }
    return std::nullopt;
}

[[nodiscard]] constexpr bool holds(int a, Op op, int b, int c)
{
    const auto result = apply(a, op, b);
    return result.has_value() && *result == c;
}

[[nodiscard]] constexpr bool inRange(int value, int minValue, int maxValue)
{
    return value >= minValue && value <= maxValue;
}

}
