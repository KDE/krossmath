/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cannedpuzzleprovider.h"
#include "gamesession.h"
#include "krossmathsettings.h"
#include "puzzle.h"
#include "sessionstate.h"
#include <utility>

namespace KrossMathTest
{

/// @p a @p op @p b = @p c on one row of five cells, all given, with an empty pool.
inline KrossMath::Puzzle givenRow(int a, KrossMath::Op op, int b, int c)
{
    using namespace KrossMath;
    Puzzle p;
    p.width = 5;
    p.height = 1;
    p.difficulty = Difficulty::Easy;
    p.grid = {Cell(NumberCell{.value = a, .given = true}),
              Cell(OperatorCell{.op = op, .given = true}),
              Cell(NumberCell{.value = b, .given = true}),
              Cell(EqualsCell{}),
              Cell(NumberCell{.value = c, .given = true})};
    p.equations = {Equation{{0, 1, 2, 3, 4}}};
    return p;
}

/// 3 + [4] = 7: blank at 2, pool {4}. The smallest puzzle.
inline KrossMath::Puzzle row()
{
    KrossMath::Puzzle p = givenRow(3, KrossMath::Op::Add, 4, 7);
    p.grid[2] = KrossMath::NumberCell{.value = 4, .given = false};
    p.pool = {KrossMath::Tile::fromNumber(4)};
    return p;
}

/// row() with the decoy 5 beside the answer, so a wrong tile is available.
inline KrossMath::Puzzle decoyRow()
{
    KrossMath::Puzzle p = row();
    p.pool = {KrossMath::Tile::fromNumber(4), KrossMath::Tile::fromNumber(5)};
    return p;
}

/// [3] + [4] = 7, pool {3, 4, 5}.
inline KrossMath::Puzzle twoBlankRow()
{
    KrossMath::Puzzle p = row();
    p.grid[0] = KrossMath::NumberCell{.value = 3, .given = false};
    p.pool = {KrossMath::Tile::fromNumber(3), KrossMath::Tile::fromNumber(4), KrossMath::Tile::fromNumber(5)};
    return p;
}

/// twoBlankRow() with one tile per blank and no decoy.
inline KrossMath::Puzzle exactPoolRow()
{
    KrossMath::Puzzle p = twoBlankRow();
    p.pool = {KrossMath::Tile::fromNumber(3), KrossMath::Tile::fromNumber(4)};
    return p;
}

/// 12 + [3] = 15 across the top and 12 − [4] = 8 down the left, sharing the 12.
/// Blanks at 2 (wants 3) and 10 (wants 4). The decoys 1 and 12 make a typed "1" ambiguous.
inline KrossMath::Puzzle grid()
{
    using namespace KrossMath;
    Puzzle p;
    p.width = 5;
    p.height = 5;
    p.difficulty = Difficulty::Medium;
    p.grid = QList<Cell>(25, Cell(Spacer{}));
    p.grid[0] = NumberCell{.value = 12, .given = true};
    p.grid[1] = OperatorCell{.op = Op::Add, .given = true};
    p.grid[2] = NumberCell{.value = 3, .given = false};
    p.grid[3] = EqualsCell{};
    p.grid[4] = NumberCell{.value = 15, .given = true};
    p.grid[5] = OperatorCell{.op = Op::Sub, .given = true};
    p.grid[10] = NumberCell{.value = 4, .given = false};
    p.grid[15] = EqualsCell{};
    p.grid[20] = NumberCell{.value = 8, .given = true};
    p.equations = {Equation{{0, 1, 2, 3, 4}}, Equation{{0, 5, 10, 15, 20}}};
    p.pool = {Tile::fromNumber(3), Tile::fromNumber(4), Tile::fromNumber(1), Tile::fromNumber(12)};
    return p;
}

/// A save of @p puzzle with nothing played.
inline KrossMath::SessionState saveOf(const KrossMath::Puzzle &puzzle)
{
    KrossMath::SessionState state;
    state.puzzle = puzzle;
    return state;
}

/// A session over a canned puzzle. It starts Idle.
struct SessionFixture {
    CannedPuzzleProvider provider;
    KrossMathSettings settings;
    KrossMath::GameSession session;

    explicit SessionFixture(KrossMath::Puzzle puzzle, bool errorCheck = true)
        : provider(std::move(puzzle))
        , session(&provider, &settings)
    {
        settings.setErrorCheck(errorCheck);
    }
};

/// A SessionFixture whose game is already running; the canned provider answers at once.
struct RunningSession : SessionFixture {
    explicit RunningSession(KrossMath::Puzzle puzzle = decoyRow(), bool errorCheck = true)
        : SessionFixture(std::move(puzzle), errorCheck)
    {
        session.newGame(KrossMath::Difficulty::Easy);
    }
};
}
