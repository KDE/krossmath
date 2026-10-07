/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gameposition.h"

#include <algorithm>

namespace KrossMath
{

void GamePosition::setPuzzle(const Puzzle &puzzle)
{
    m_puzzle = puzzle;
    reset();
}

void GamePosition::reset()
{
    m_placed = QList<std::optional<Placed>>(m_puzzle.grid.size(), std::nullopt);
    m_error = QList<bool>(m_puzzle.grid.size(), false);
    m_used = QList<bool>(m_puzzle.pool.size(), false);
}

const Puzzle &GamePosition::puzzle() const
{
    return m_puzzle;
}

int GamePosition::columns() const
{
    return m_puzzle.width;
}

int GamePosition::rows() const
{
    return m_puzzle.height;
}

int GamePosition::cellCount() const
{
    return static_cast<int>(m_puzzle.grid.size());
}

int GamePosition::poolSize() const
{
    return static_cast<int>(m_puzzle.pool.size());
}

bool GamePosition::isBlank(int cellIndex) const
{
    return isCell(cellIndex) && blankTile(m_puzzle.grid[cellIndex]).has_value();
}

CellKind GamePosition::cellKind(int cellIndex) const
{
    return isCell(cellIndex) ? KrossMath::cellKind(m_puzzle.grid[cellIndex]) : CellKind::Spacer;
}

std::optional<Tile> GamePosition::shownTile(int cellIndex) const
{
    if (!isCell(cellIndex)) {
        return std::nullopt;
    }
    if (isBlank(cellIndex)) {
        const auto placed = placedAt(cellIndex);
        return placed.has_value() ? std::optional(placed->tile) : std::nullopt;
    }
    const Cell &cell = m_puzzle.grid[cellIndex];
    if (const auto *n = std::get_if<NumberCell>(&cell)) {
        return Tile::fromNumber(n->value);
    }
    if (const auto *o = std::get_if<OperatorCell>(&cell)) {
        return Tile::fromOp(o->op);
    }
    return std::nullopt;
}

QString GamePosition::cellText(int cellIndex) const
{
    if (const auto tile = shownTile(cellIndex)) {
        return tile->text();
    }
    return cellKind(cellIndex) == CellKind::Equals ? QStringLiteral("=") : QString();
}

bool GamePosition::isEmpty(int cellIndex) const
{
    return isBlank(cellIndex) && !m_placed[cellIndex].has_value();
}

std::optional<GamePosition::Placed> GamePosition::placedAt(int cellIndex) const
{
    return m_placed.value(cellIndex, std::nullopt);
}

bool GamePosition::matchesSolution(int cellIndex) const
{
    const auto placed = placedAt(cellIndex);
    const std::optional<Tile> solution = solutionTile(cellIndex);
    return placed.has_value() && solution.has_value() && placed->tile == *solution;
}

std::optional<Tile> GamePosition::solutionTile(int cellIndex) const
{
    if (!isCell(cellIndex)) {
        return std::nullopt;
    }
    return blankTile(m_puzzle.grid[cellIndex]);
}

QList<int> GamePosition::blankCells() const
{
    QList<int> result;
    for (int i = 0; i < m_puzzle.grid.size(); ++i) {
        if (isBlank(i)) {
            result.append(i);
        }
    }
    return result;
}

bool GamePosition::hasError(int cellIndex) const
{
    return m_error.value(cellIndex, false);
}

bool GamePosition::setError(int cellIndex, bool error)
{
    if (cellIndex < 0 || cellIndex >= m_error.size() || m_error[cellIndex] == error) {
        return false;
    }
    m_error[cellIndex] = error;
    return true;
}

std::optional<Tile> GamePosition::tileAt(int tileIndex) const
{
    if (tileIndex < 0 || tileIndex >= m_puzzle.pool.size()) {
        return std::nullopt;
    }
    return m_puzzle.pool.at(tileIndex);
}

bool GamePosition::isUsed(int tileIndex) const
{
    // Out of range counts as used.
    return m_used.value(tileIndex, true);
}

int GamePosition::findFree(const Tile &tile) const
{
    for (int i = 0; i < m_puzzle.pool.size(); ++i) {
        if (!m_used[i] && m_puzzle.pool[i] == tile) {
            return i;
        }
    }
    return -1;
}

bool GamePosition::place(int cellIndex, int tileIndex)
{
    if (isUsed(tileIndex) || !isEmpty(cellIndex)) {
        return false;
    }
    // isUsed() is true outside the pool, so the index is valid here.
    const Tile &tile = m_puzzle.pool.at(tileIndex);
    const bool isNumberCell = std::holds_alternative<NumberCell>(m_puzzle.grid[cellIndex]);
    if (isNumberCell != (tile.kind == Tile::Kind::Number)) {
        return false;
    }
    m_placed[cellIndex] = Placed{.tileIndex = tileIndex, .tile = tile};
    m_error[cellIndex] = false;
    m_used[tileIndex] = true;
    return true;
}

std::optional<GamePosition::Placed> GamePosition::clearCell(int cellIndex)
{
    if (cellIndex < 0 || cellIndex >= m_placed.size()) {
        return std::nullopt;
    }
    std::optional<Placed> &slot = m_placed[cellIndex];
    if (!slot.has_value()) {
        return std::nullopt;
    }
    const Placed removed = *slot;
    slot.reset();
    m_error[cellIndex] = false;
    m_used[removed.tileIndex] = false;
    return removed;
}

bool GamePosition::isComplete() const
{
    return allBlanks([this](int i) {
        return m_placed[i].has_value();
    });
}

bool GamePosition::isSolved() const
{
    return allBlanks([this](int i) {
        return matchesSolution(i);
    });
}

bool GamePosition::isCell(int cellIndex) const
{
    return cellIndex >= 0 && cellIndex < m_puzzle.grid.size();
}

bool GamePosition::allBlanks(const std::function<bool(int)> &predicate) const
{
    const auto blanks = blankCells();
    // No blanks means no puzzle.
    return !blanks.isEmpty() && std::ranges::all_of(blanks, predicate);
}

}
