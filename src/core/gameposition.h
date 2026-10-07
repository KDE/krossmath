/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzle.h"
#include <QString>
#include <functional>
#include <optional>

namespace KrossMath
{

/// The puzzle and the player's progress on it.
class GamePosition
{
public:
    /// A tile in a cell, and its index in the pool.
    struct Placed {
        int tileIndex = -1;
        Tile tile;
        friend bool operator==(const Placed &, const Placed &) = default;
    };

    void setPuzzle(const Puzzle &puzzle);
    /// Back to the starting position of the same puzzle.
    void reset();
    [[nodiscard]] const Puzzle &puzzle() const;

    [[nodiscard]] int columns() const;
    [[nodiscard]] int rows() const;
    [[nodiscard]] int cellCount() const;
    [[nodiscard]] int poolSize() const;

    /// True only for cells the player fills.
    [[nodiscard]] bool isBlank(int cellIndex) const;

    /// Spacer for indices off the board.
    [[nodiscard]] CellKind cellKind(int cellIndex) const;

    /// The given tile, or the one placed in a blank; empty for other cells.
    [[nodiscard]] std::optional<Tile> shownTile(int cellIndex) const;
    [[nodiscard]] QString cellText(int cellIndex) const;
    [[nodiscard]] bool isEmpty(int cellIndex) const;
    [[nodiscard]] std::optional<Placed> placedAt(int cellIndex) const;
    [[nodiscard]] bool matchesSolution(int cellIndex) const;
    /// Empty unless the cell is a blank.
    [[nodiscard]] std::optional<Tile> solutionTile(int cellIndex) const;
    [[nodiscard]] QList<int> blankCells() const;
    /// Cleared when the cell is refilled or emptied.
    [[nodiscard]] bool hasError(int cellIndex) const;
    /// Returns whether the mark changed.
    bool setError(int cellIndex, bool error);

    [[nodiscard]] std::optional<Tile> tileAt(int tileIndex) const;
    [[nodiscard]] bool isUsed(int tileIndex) const;
    /// A free tile equal to @p tile, or -1.
    [[nodiscard]] int findFree(const Tile &tile) const;

    /// Only a free tile of the right kind into an empty blank.
    bool place(int cellIndex, int tileIndex);
    /// Returns the tile to the pool.
    std::optional<Placed> clearCell(int cellIndex);

    [[nodiscard]] bool isComplete() const;
    [[nodiscard]] bool isSolved() const;

private:
    [[nodiscard]] bool isCell(int cellIndex) const;
    [[nodiscard]] bool allBlanks(const std::function<bool(int)> &predicate) const;

    Puzzle m_puzzle;
    QList<std::optional<Placed>> m_placed;
    QList<bool> m_error;
    QList<bool> m_used;
};

}
