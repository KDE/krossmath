/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gameposition.h"
#include "generator.h"
#include "testpuzzles.h"
#include <QTest>

using namespace KrossMath;
using namespace KrossMathTest;

namespace
{
// Every cell kind: spacer, given number, given operator, blank number, equals, given number.
Puzzle spacedPuzzle()
{
    Puzzle p = row();
    p.width = 6;
    p.grid.prepend(Cell(Spacer{}));
    p.equations = {Equation{{1, 2, 3, 4, 5}}};
    return p;
}
}

class PositionTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void everyCellKnowsItsKind()
    {
        GamePosition position;
        position.setPuzzle(spacedPuzzle());
        QCOMPARE(position.cellKind(0), CellKind::Spacer);
        QCOMPARE(position.cellKind(1), CellKind::Number);
        QCOMPARE(position.cellKind(2), CellKind::Operator);
        QCOMPARE(position.cellKind(3), CellKind::Number);
        QCOMPARE(position.cellKind(4), CellKind::Equals);
        QCOMPARE(position.cellKind(5), CellKind::Number);
        // Off the board in either direction.
        QCOMPARE(position.cellKind(6), CellKind::Spacer);
        QCOMPARE(position.cellKind(-1), CellKind::Spacer);
    }
    void everyCellKnowsItsText()
    {
        GamePosition position;
        position.setPuzzle(spacedPuzzle());
        QCOMPARE(position.cellText(0), QString());
        QCOMPARE(position.cellText(1), QStringLiteral("3"));
        QCOMPARE(position.cellText(2), QString(opChar(Op::Add)));
        QCOMPARE(position.cellText(4), QStringLiteral("="));
        QCOMPARE(position.cellText(6), QString());
        QCOMPARE(position.cellText(-1), QString());

        // A blank shows its tile, and nothing once the tile leaves.
        QCOMPARE(position.cellText(3), QString());
        QVERIFY(position.place(3, 0));
        QCOMPARE(position.cellText(3), QStringLiteral("4"));
        QVERIFY(position.clearCell(3).has_value());
        QCOMPARE(position.cellText(3), QString());
    }
    void geometryComesFromThePuzzle()
    {
        GamePosition position;
        position.setPuzzle(row());
        QCOMPARE(position.columns(), 5);
        QCOMPARE(position.rows(), 1);
        QCOMPARE(position.cellCount(), 5);
        QCOMPARE(position.poolSize(), 1);
        QCOMPARE(position.blankCells(), QList<int>{2});
    }
    void onlyUnfilledCellsAreBlank()
    {
        GamePosition position;
        position.setPuzzle(row());
        QVERIFY(position.isBlank(2));
        QVERIFY(position.isEmpty(2));
        QVERIFY(!position.isBlank(0)); // a given number
        QVERIFY(!position.isBlank(3)); // the equals sign
        QVERIFY(!position.isBlank(99)); // off the board
    }
    void placingUsesTheTileAndClearingReturnsIt()
    {
        GamePosition position;
        position.setPuzzle(row());
        QVERIFY(!position.isUsed(0));

        QVERIFY(position.place(2, 0));
        QCOMPARE(position.placedAt(2)->tileIndex, 0);
        QVERIFY(position.isUsed(0)); // used by the same call
        QVERIFY(!position.isEmpty(2));

        const auto removed = position.clearCell(2);
        QVERIFY(removed.has_value());
        QCOMPARE(removed->tileIndex, 0);
        QVERIFY(!position.isUsed(0)); // returned by the same call
        QVERIFY(position.isEmpty(2));
    }
    void aUsedTileCannotBePlacedTwice()
    {
        GamePosition position;
        position.setPuzzle(twoBlankRow());
        QVERIFY(position.place(2, 1));
        QVERIFY(!position.place(0, 1)); // an empty blank, but the tile is used
        QVERIFY(position.isEmpty(0));
    }
    void placingRefusesWhatTheRulesRefuse()
    {
        GamePosition position;
        position.setPuzzle(row());
        QVERIFY(!position.place(0, 0)); // a given cell
        QVERIFY(!position.place(3, 0)); // the equals sign
        QVERIFY(!position.place(99, 0)); // off the board
        QVERIFY(!position.place(2, 99)); // no such tile
        QVERIFY(!position.isUsed(0)); // and no tile was used on the way
    }
    void kindMismatchIsRefused()
    {
        Puzzle p = row();
        p.pool = {Tile::fromOp(Op::Add)};
        GamePosition position;
        position.setPuzzle(p);
        QVERIFY(!position.place(2, 0)); // an operator tile into a number blank
        QVERIFY(!position.isUsed(0));
    }
    void clearingAnEmptyCellChangesNothing()
    {
        GamePosition position;
        position.setPuzzle(row());
        QVERIFY(!position.clearCell(2).has_value());
        QVERIFY(!position.clearCell(0).has_value()); // a given cell
        QVERIFY(!position.clearCell(99).has_value());
    }
    void completeAndSolvedAreDifferentQuestions()
    {
        GamePosition position;
        position.setPuzzle(decoyRow());
        QVERIFY(!position.isComplete());
        QVERIFY(position.place(2, 1)); // the decoy 5, not the 4 the cell wants
        QVERIFY(position.isComplete());
        QVERIFY(!position.isSolved());
        QVERIFY(!position.matchesSolution(2));

        QVERIFY(position.clearCell(2).has_value());
        QVERIFY(position.place(2, 0));
        QVERIFY(position.isSolved());
        QVERIFY(position.matchesSolution(2));
    }
    void anEmptyPositionIsNeverCompleteOrSolved()
    {
        const GamePosition position;
        QVERIFY(!position.isComplete());
        QVERIFY(!position.isSolved());
    }
    void solutionTileIsOnlyForBlanks()
    {
        GamePosition position;
        position.setPuzzle(row());
        QCOMPARE(position.solutionTile(2), Tile::fromNumber(4));
        QVERIFY(!position.solutionTile(0).has_value()); // a given
        QVERIFY(!position.solutionTile(3).has_value()); // the equals sign
    }
    void findFreeSkipsUsedTiles()
    {
        Puzzle p = row();
        p.pool = {Tile::fromNumber(4), Tile::fromNumber(4), Tile::fromOp(Op::Mul)};
        GamePosition position;
        position.setPuzzle(p);
        QCOMPARE(position.findFree(Tile::fromNumber(4)), 0);
        QVERIFY(position.place(2, 0));
        QCOMPARE(position.findFree(Tile::fromNumber(4)), 1);
        QCOMPARE(position.findFree(Tile::fromNumber(9)), -1);
        QCOMPARE(position.findFree(Tile::fromOp(Op::Mul)), 2);
    }
    // So callers can pass a stale index to place() without checking it.
    void anOutOfRangeTileReadsAsUsed()
    {
        GamePosition position;
        position.setPuzzle(row());
        QVERIFY(position.isUsed(-1));
        QVERIFY(position.isUsed(99));
        QVERIFY(!position.tileAt(99).has_value());
    }
    void errorMarksAreSetClearedAndReportChange()
    {
        GamePosition position;
        position.setPuzzle(decoyRow());
        QVERIFY(!position.hasError(2));
        QVERIFY(position.setError(2, true));
        QVERIFY(position.hasError(2));
        QVERIFY(!position.setError(2, true)); // no change, so nothing to report
        QVERIFY(position.setError(2, false));
        QVERIFY(!position.setError(99, true)); // off the board
    }
    void fillingOrEmptyingACellClearsItsMark()
    {
        GamePosition position;
        position.setPuzzle(decoyRow());
        QVERIFY(position.place(2, 1)); // the wrong tile
        QVERIFY(position.setError(2, true));
        QVERIFY(position.clearCell(2).has_value());
        QVERIFY(!position.hasError(2)); // emptying cleared it
        QVERIFY(position.setError(2, true));
        QVERIFY(position.place(2, 0));
        QVERIFY(!position.hasError(2)); // and so did refilling
    }
    void resetEmptiesEverythingAndKeepsThePuzzle()
    {
        GamePosition position;
        position.setPuzzle(decoyRow());
        QVERIFY(position.place(2, 1));
        QVERIFY(position.setError(2, true));

        position.reset();
        QCOMPARE(position.puzzle(), decoyRow());
        QVERIFY(position.isEmpty(2));
        QVERIFY(!position.isUsed(0));
        QVERIFY(!position.isUsed(1));
        QVERIFY(!position.hasError(2));
    }
    void worksWithAGeneratedPuzzle()
    {
        const auto p = generate(Difficulty::VeryHard, 11);
        QVERIFY(p.has_value());
        GamePosition position;
        position.setPuzzle(*p);
        const auto blanks = position.blankCells();
        QCOMPARE(blanks.size(), p->pool.size());
        QVERIFY(!position.isComplete());
        for (int cellIndex : blanks) {
            const auto solution = position.solutionTile(cellIndex);
            QVERIFY(solution.has_value());
            const int tileIndex = position.findFree(*solution);
            QVERIFY(tileIndex >= 0);
            QVERIFY(position.place(cellIndex, tileIndex));
        }
        QVERIFY(position.isComplete());
        QVERIFY(position.isSolved());
    }
};

QTEST_APPLESS_MAIN(PositionTest)
#include "positiontest.moc"
