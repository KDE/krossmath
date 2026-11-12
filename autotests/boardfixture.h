/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "boardcontroller.h"
#include "testpuzzles.h"
#include <utility>

namespace KrossMathTest
{

/// A running game with a controller attached before it started, as the window does it.
struct BoardFixture : SessionFixture {
    KrossMath::BoardController controller;

    explicit BoardFixture(KrossMath::Puzzle puzzle = grid())
        : SessionFixture(std::move(puzzle))
    {
        controller.setSession(&session);
        session.newGame(KrossMath::Difficulty::Easy);
    }
};

inline QString cellDescription(const KrossMath::BoardController &controller, int cellIndex)
{
    return controller.board()->index(cellIndex, 0).data(KrossMath::BoardModel::DescriptionRole).toString();
}

inline QString tileDescription(const KrossMath::BoardController &controller, int tileIndex)
{
    return controller.pool()->index(tileIndex, 0).data(KrossMath::PoolModel::DescriptionRole).toString();
}

}
