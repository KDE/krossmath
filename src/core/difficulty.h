/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include <QList>

namespace KrossMath
{

enum class Difficulty {
    Easy,
    Medium,
    Hard,
    VeryHard,
};

struct DifficultyParams {
    int minValue;
    int maxValue;
    QList<Op> allowedOps;
    /// How often each operator in allowedOps is tried first.
    QList<int> opWeights;
    int blankNumbersMin;
    int blankNumbersMax;
    int blankOpsMin;
    int blankOpsMax;
};

[[nodiscard]] inline DifficultyParams paramsFor(Difficulty difficulty)
{
    switch (difficulty) {
    case Difficulty::Easy:
        return {.minValue = 1,
                .maxValue = 10,
                .allowedOps = {Op::Add, Op::Sub},
                .opWeights = {1, 1},
                .blankNumbersMin = 3,
                .blankNumbersMax = 3,
                .blankOpsMin = 0,
                .blankOpsMax = 0};
    case Difficulty::Medium:
        return {.minValue = 1,
                .maxValue = 20,
                .allowedOps = {Op::Add, Op::Sub, Op::Mul},
                .opWeights = {1, 1, 1},
                .blankNumbersMin = 6,
                .blankNumbersMax = 6,
                .blankOpsMin = 0,
                .blankOpsMax = 0};
    case Difficulty::Hard:
        return {.minValue = 1,
                .maxValue = 50,
                .allowedOps = {Op::Add, Op::Sub, Op::Mul, Op::Div},
                .opWeights = {1, 1, 1, 1},
                .blankNumbersMin = 7,
                .blankNumbersMax = 8,
                .blankOpsMin = 0,
                .blankOpsMax = 0};
    case Difficulty::VeryHard:
        return {.minValue = 1,
                .maxValue = 99,
                .allowedOps = {Op::Add, Op::Sub, Op::Mul, Op::Div},
                // Products are harder to fit in the wider range, so favour them.
                .opWeights = {2, 2, 3, 3},
                .blankNumbersMin = 7,
                .blankNumbersMax = 8,
                .blankOpsMin = 2,
                .blankOpsMax = 3};
    }
    return {};
}

}
