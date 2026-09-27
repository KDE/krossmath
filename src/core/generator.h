/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzle.h"
#include "solver.h"
#include <optional>

namespace KrossMath
{

/// A puzzle with exactly one solution; the same seed always gives the same puzzle.
/// Empty when cancelled or when every attempt fails.
[[nodiscard]] std::optional<Puzzle> generate(Difficulty difficulty, quint32 seed, const std::function<bool()> &cancelled = neverCancelled);
}
