/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionstore.h"

#include "krossmath_debug.h"
#include "rules.h"
#include "scoring.h"
#include <KConfigGroup>
#include <algorithm>
#include <limits>

namespace KrossMath
{

namespace
{
constexpr QLatin1String kGroup("Session");

// Grid: kind, value and given for each cell. Equations: five cell indices each. Pool: kind and value for each tile.
void writePuzzle(KConfigGroup &group, const Puzzle &puzzle)
{
    QList<int> grid;
    for (const Cell &cell : puzzle.grid) {
        int value = 0;
        bool given = false;
        if (const auto *n = std::get_if<NumberCell>(&cell)) {
            value = n->value;
            given = n->given;
        } else if (const auto *o = std::get_if<OperatorCell>(&cell)) {
            value = static_cast<int>(o->op);
            given = o->given;
        }
        grid << static_cast<int>(cellKind(cell)) << value << given;
    }
    QList<int> equations;
    for (const Equation &eq : puzzle.equations) {
        equations.append(QList<int>(eq.cells.cbegin(), eq.cells.cend()));
    }
    QList<int> pool;
    for (const Tile &tile : puzzle.pool) {
        pool << static_cast<int>(tile.kind) << (tile.kind == Tile::Kind::Number ? tile.number : static_cast<int>(tile.op));
    }
    group.writeEntry("Difficulty", static_cast<int>(puzzle.difficulty));
    group.writeEntry("Width", puzzle.width);
    group.writeEntry("Height", puzzle.height);
    group.writeEntry("Grid", grid);
    group.writeEntry("Equations", equations);
    group.writeEntry("Pool", pool);
}

std::optional<Puzzle> readPuzzle(const KConfigGroup &group, Difficulty difficulty)
{
    const auto grid = group.readEntry("Grid", QList<int>());
    const auto equations = group.readEntry("Equations", QList<int>());
    const auto pool = group.readEntry("Pool", QList<int>());
    // An empty pool would be a puzzle without blanks.
    if (grid.size() % 3 != 0 || equations.size() % 5 != 0 || pool.isEmpty() || pool.size() % 2 != 0) {
        return std::nullopt;
    }
    Puzzle puzzle;
    puzzle.width = group.readEntry("Width", 0);
    puzzle.height = group.readEntry("Height", 0);
    puzzle.difficulty = difficulty;
    const DifficultyParams params = paramsFor(difficulty);
    for (qsizetype i = 0; i < grid.size(); i += 3) {
        const int value = grid.at(i + 1);
        const bool given = grid.at(i + 2) != 0;
        switch (grid.at(i)) {
        case static_cast<int>(CellKind::Spacer):
            puzzle.grid.append(Spacer{});
            break;
        case static_cast<int>(CellKind::Number):
            // Within the level, so checking the equations cannot overflow.
            if (!Rules::inRange(value, params.minValue, params.maxValue)) {
                return std::nullopt;
            }
            puzzle.grid.append(NumberCell{.value = value, .given = given});
            break;
        case static_cast<int>(CellKind::Operator):
            if (!Rules::inRange(value, static_cast<int>(Op::Add), static_cast<int>(Op::Div))) {
                return std::nullopt;
            }
            puzzle.grid.append(OperatorCell{.op = static_cast<Op>(value), .given = given});
            break;
        case static_cast<int>(CellKind::Equals):
            puzzle.grid.append(EqualsCell{});
            break;
        default:
            return std::nullopt;
        }
    }
    for (qsizetype i = 0; i < equations.size(); i += 5) {
        Equation eq;
        std::copy_n(equations.cbegin() + i, eq.cells.size(), eq.cells.begin());
        puzzle.equations.append(eq);
    }
    for (qsizetype i = 0; i < pool.size(); i += 2) {
        const int value = pool.at(i + 1);
        if (pool.at(i) == static_cast<int>(Tile::Kind::Number)) {
            puzzle.pool.append(Tile::fromNumber(value));
        } else if (pool.at(i) == static_cast<int>(Tile::Kind::Operator)) {
            puzzle.pool.append(Tile::fromOp(static_cast<Op>(value)));
        } else {
            return std::nullopt;
        }
    }
    if (!puzzle.isValid()) {
        return std::nullopt;
    }
    return puzzle;
}
}

SessionStore::SessionStore(KSharedConfig::Ptr config)
    : m_config(std::move(config))
{
}

void SessionStore::save(const SessionState &state)
{
    QList<int> cells;
    QList<int> tiles;
    for (const auto &placement : state.placements) {
        cells.append(placement.cellIndex);
        tiles.append(placement.tileIndex);
    }
    KConfigGroup group = m_config->group(kGroup);
    writePuzzle(group, state.puzzle);
    group.writeEntry("ElapsedSeconds", state.elapsedSeconds);
    group.writeEntry("Hints", state.hints);
    group.writeEntry("Errors", state.errors);
    group.writeEntry("ScoreEligible", state.scoreEligible);
    group.writeEntry("ErrorCheck", state.errorCheck);
    group.writeEntry("Cells", cells);
    group.writeEntry("Tiles", tiles);
    group.sync();
}

std::optional<SessionState> SessionStore::load()
{
    const KConfigGroup group = m_config->group(kGroup);
    if (!group.exists()) {
        return std::nullopt;
    }
    // An unreadable number reads as -1, which is refused below.
    SessionState state;
    const int difficulty = group.readEntry("Difficulty", -1);
    state.elapsedSeconds = group.readEntry("ElapsedSeconds", -1);
    state.hints = group.readEntry("Hints", -1);
    state.errors = group.readEntry("Errors", -1);
    state.scoreEligible = group.readEntry("ScoreEligible", false);
    state.errorCheck = group.readEntry("ErrorCheck", false);
    const auto cells = group.readEntry("Cells", QList<int>());
    const auto tiles = group.readEntry("Tiles", QList<int>());
    if (difficulty < static_cast<int>(Difficulty::Easy) || difficulty > static_cast<int>(Difficulty::VeryHard)) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: the difficulty is not one this build knows";
    } else if (state.elapsedSeconds < 0 || state.hints < 0 || state.errors < 0 || cells.size() != tiles.size()) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: a required field is missing, mistyped or negative";
    } else if (state.elapsedSeconds + Scoring::widePenalty(state.hints, state.errors) > std::numeric_limits<int>::max()) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: its counters overflow the score";
    } else if (auto puzzle = readPuzzle(group, static_cast<Difficulty>(difficulty))) {
        state.puzzle = std::move(*puzzle);
        for (qsizetype i = 0; i < cells.size(); ++i) {
            state.placements.append({.cellIndex = cells.at(i), .tileIndex = tiles.at(i)});
        }
        return state;
    } else {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: its puzzle is not valid";
    }
    clear();
    return std::nullopt;
}

void SessionStore::clear()
{
    m_config->deleteGroup(kGroup);
    m_config->sync();
}

}
