/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>

namespace KrossMath
{

/// m:ss below an hour, h:mm:ss from there.
[[nodiscard]] QString formatDuration(int seconds);

/// Empty while there is no penalty.
[[nodiscard]] QString penaltyText(int penaltySeconds);

/// @p tablePosition is 1 for the top score and 0 when the score did not place.
[[nodiscard]] QString resultText(int elapsedSeconds, int hints, int errors, int score, bool scoreEligible, int tablePosition);

}
