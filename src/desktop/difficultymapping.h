/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "difficulty.h"
#include <KGameDifficulty>

namespace KrossMath
{

[[nodiscard]] KGameDifficultyLevel::StandardLevel standardLevelFor(Difficulty difficulty);
/// Easy for any level KrossMath does not use.
[[nodiscard]] Difficulty difficultyFor(KGameDifficultyLevel::StandardLevel level);

}
