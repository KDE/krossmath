/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QtGlobal>
#include <algorithm>
#include <limits>

namespace KrossMath::Scoring
{

/// Seconds added per hint and per wrong tile.
inline constexpr int hintPenaltySeconds = 15;
inline constexpr int errorPenaltySeconds = 5;

/// The penalty before it is clamped to int.
[[nodiscard]] constexpr qint64 widePenalty(int hints, int errors)
{
    return static_cast<qint64>(hintPenaltySeconds) * hints + static_cast<qint64>(errorPenaltySeconds) * errors;
}

/// Clamps rather than wraps, so an overflow cannot become a top score.
[[nodiscard]] constexpr int saturated(qint64 wide)
{
    return static_cast<int>(std::clamp<qint64>(wide, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
}

[[nodiscard]] constexpr int penalty(int hints, int errors)
{
    return saturated(widePenalty(hints, errors));
}

/// Final score in seconds; lower is better.
[[nodiscard]] constexpr int score(int elapsedSeconds, int hints, int errors)
{
    return saturated(static_cast<qint64>(elapsedSeconds) + widePenalty(hints, errors));
}

}
