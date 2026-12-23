/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "difficultymapping.h"

namespace KrossMath
{

KGameDifficultyLevel::StandardLevel standardLevelFor(Difficulty difficulty)
{
    switch (difficulty) {
    case Difficulty::Easy:
        return KGameDifficultyLevel::Easy;
    case Difficulty::Medium:
        return KGameDifficultyLevel::Medium;
    case Difficulty::Hard:
        return KGameDifficultyLevel::Hard;
    case Difficulty::VeryHard:
        return KGameDifficultyLevel::VeryHard;
    }
    return KGameDifficultyLevel::Easy;
}

Difficulty difficultyFor(KGameDifficultyLevel::StandardLevel level)
{
    switch (level) {
    case KGameDifficultyLevel::Medium:
        return Difficulty::Medium;
    case KGameDifficultyLevel::Hard:
        return Difficulty::Hard;
    case KGameDifficultyLevel::VeryHard:
        return Difficulty::VeryHard;
    default:
        return Difficulty::Easy;
    }
}

}
