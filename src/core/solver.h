/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzle.h"
#include <functional>

namespace KrossMath
{

[[nodiscard]] inline bool neverCancelled()
{
    return false;
}

/// Counts the ways the pool can fill the blanks, stopping at @p cap.
/// Gives up early once @p cancelled returns true.
[[nodiscard]] int countSolutions(const Puzzle &puzzle, int cap = 2, const std::function<bool()> &cancelled = neverCancelled);
}
