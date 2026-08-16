/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <array>

namespace KrossMath
{

/// Indices into Puzzle::grid, in order: a, op, b, equals, result.
struct Equation {
    std::array<int, 5> cells{};

    [[nodiscard]] constexpr int a() const
    {
        return cells[0];
    }
    [[nodiscard]] constexpr int op() const
    {
        return cells[1];
    }
    [[nodiscard]] constexpr int b() const
    {
        return cells[2];
    }
    [[nodiscard]] constexpr int equalsSign() const
    {
        return cells[3];
    }
    [[nodiscard]] constexpr int result() const
    {
        return cells[4];
    }

    friend bool operator==(const Equation &, const Equation &) = default;
};

}
