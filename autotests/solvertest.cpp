/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "solver.h"
#include "testpuzzles.h"
#include <QTest>

using namespace KrossMath;
using namespace KrossMathTest;

namespace
{
void blankNumber(Puzzle &p, int cellIndex)
{
    auto n = std::get<NumberCell>(p.grid[cellIndex]);
    n.given = false;
    p.grid[cellIndex] = n;
    p.pool.append(Tile::fromNumber(n.value));
}

void blankOperatorCell(Puzzle &p, int cellIndex)
{
    auto o = std::get<OperatorCell>(p.grid[cellIndex]);
    o.given = false;
    p.grid[cellIndex] = o;
    p.pool.append(Tile::fromOp(o.op));
}
}

class SolverTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void uniqueSingleBlank()
    {
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 2);
        QCOMPARE(countSolutions(p), 1);
    }
    void twoSolutionsSymmetricAdd()
    {
        // [_] + [_] = 7 with pool {3, 4}: 3+4 and 4+3.
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 0);
        blankNumber(p, 2);
        QCOMPARE(countSolutions(p), 2);
    }
    void zeroSolutions()
    {
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 0);
        blankNumber(p, 2);
        p.grid[4] = Cell(NumberCell{.value = 8, .given = true}); // pool {3,4} can't reach 8
        QCOMPARE(countSolutions(p), 0);
    }
    void equalTilesCountOnce()
    {
        // [_] + [_] = 6 with pool {3, 3}: one distinct assignment.
        auto p = givenRow(3, Op::Add, 3, 6);
        blankNumber(p, 0);
        blankNumber(p, 2);
        QCOMPARE(countSolutions(p), 1);
    }
    void blankOperator()
    {
        // 8 [?] 2 = 4 with op pool {Div}: unique.
        auto p = givenRow(8, Op::Div, 2, 4);
        blankOperatorCell(p, 1);
        QCOMPARE(countSolutions(p), 1);
    }
    void anOperatorTriedEarlierIsTakenBack()
    {
        // 2 [×] 2 = 4 over 1 [+] [1] = 2. With + in the top row, × fails below;
        // that × must not stay there when × is tried in the top row.
        Puzzle p;
        p.width = 5;
        p.height = 2;
        p.difficulty = Difficulty::Easy;
        p.grid = {Cell(NumberCell{.value = 2, .given = true}),
                  Cell(OperatorCell{.op = Op::Mul, .given = true}),
                  Cell(NumberCell{.value = 2, .given = true}),
                  Cell(EqualsCell{}),
                  Cell(NumberCell{.value = 4, .given = true}),
                  Cell(NumberCell{.value = 1, .given = true}),
                  Cell(OperatorCell{.op = Op::Add, .given = true}),
                  Cell(NumberCell{.value = 1, .given = true}),
                  Cell(EqualsCell{}),
                  Cell(NumberCell{.value = 2, .given = true})};
        p.equations = {Equation{{0, 1, 2, 3, 4}}, Equation{{5, 6, 7, 8, 9}}};
        blankOperatorCell(p, 1);
        blankOperatorCell(p, 6);
        blankNumber(p, 7);
        QCOMPARE(countSolutions(p), 1);
    }
    void capStopsCounting()
    {
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 0);
        blankNumber(p, 2);
        QCOMPARE(countSolutions(p, 1), 1);
    }
    void solverIgnoresCanonicalValuesInBlanks()
    {
        // The blank stores 4, but the pool only offers 5: the solver must not peek.
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 2);
        p.pool.last().number = 5;
        QCOMPARE(countSolutions(p), 0);
    }
    // Cancelled before it starts.
    void cancelledSearchFindsNothing()
    {
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 0);
        blankNumber(p, 2);
        const auto cancelled = [] {
            return true;
        };
        QCOMPARE(countSolutions(p, 2, cancelled), 0);
    }
    // Never cancelled.
    void uncancelledSearchStillFindsBoth()
    {
        auto p = givenRow(3, Op::Add, 4, 7);
        blankNumber(p, 0);
        blankNumber(p, 2);
        const auto cancelled = [] {
            return false;
        };
        QCOMPARE(countSolutions(p, 2, cancelled), 2);
    }
};

QTEST_APPLESS_MAIN(SolverTest)
#include "solvertest.moc"
