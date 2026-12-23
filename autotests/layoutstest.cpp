/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "layouts.h"
#include <QTest>
#include <algorithm>
#include <set>

using namespace KrossMath;

class LayoutsTest : public QObject
{
    Q_OBJECT

    static bool structurallyValid(const Layout &layout)
    {
        if (layout.skeleton.size() != qsizetype{layout.width} * layout.height) {
            return false;
        }
        std::set<int> usedCells;
        for (const Equation &eq : layout.equations) {
            for (int idx : eq.cells) {
                if (idx < 0 || idx >= layout.skeleton.size()) {
                    return false;
                }
                usedCells.insert(idx);
            }
            if (!std::holds_alternative<NumberCell>(layout.skeleton[eq.a()]) || !std::holds_alternative<OperatorCell>(layout.skeleton[eq.op()])
                || !std::holds_alternative<NumberCell>(layout.skeleton[eq.b()]) || !std::holds_alternative<EqualsCell>(layout.skeleton[eq.equalsSign()])
                || !std::holds_alternative<NumberCell>(layout.skeleton[eq.result()])) {
                return false;
            }
        }
        // Every non-spacer cell belongs to at least one equation.
        for (int i = 0; i < layout.skeleton.size(); ++i) {
            if (!std::holds_alternative<Spacer>(layout.skeleton[i]) && !usedCells.contains(i)) {
                return false;
            }
        }
        return true;
    }

    template<typename Kind>
    static int cellsOfKind(const Layout &layout)
    {
        return static_cast<int>(std::count_if(layout.skeleton.cbegin(), layout.skeleton.cend(), [](const Cell &cell) {
            return std::holds_alternative<Kind>(cell);
        }));
    }

private Q_SLOTS:
    void equationCountsPerDifficulty_data()
    {
        QTest::addColumn<int>("difficulty");
        QTest::addColumn<int>("equations");
        QTest::newRow("easy") << static_cast<int>(Difficulty::Easy) << 2;
        QTest::newRow("medium") << static_cast<int>(Difficulty::Medium) << 4;
        QTest::newRow("hard") << static_cast<int>(Difficulty::Hard) << 6;
        QTest::newRow("very hard") << static_cast<int>(Difficulty::VeryHard) << 6;
    }
    void equationCountsPerDifficulty()
    {
        QFETCH(int, difficulty);
        QFETCH(int, equations);
        const auto d = Difficulty(difficulty);
        const Layout layout = layoutFor(d);
        QCOMPARE(layout.equations.size(), equations);
        QVERIFY(structurallyValid(layout));
    }
    // Exact spares, so a change to the margin shows.
    void spareCellsPerDifficulty_data()
    {
        QTest::addColumn<int>("difficulty");
        QTest::addColumn<int>("spareNumbers");
        QTest::addColumn<int>("spareOperators");
        QTest::newRow("easy") << static_cast<int>(Difficulty::Easy) << 2 << 2;
        QTest::newRow("medium") << static_cast<int>(Difficulty::Medium) << 2 << 4;
        QTest::newRow("hard") << static_cast<int>(Difficulty::Hard) << 1 << 6;
        QTest::newRow("very hard") << static_cast<int>(Difficulty::VeryHard) << 1 << 3;
    }
    void spareCellsPerDifficulty()
    {
        QFETCH(int, difficulty);
        QFETCH(int, spareNumbers);
        QFETCH(int, spareOperators);
        const auto d = Difficulty(difficulty);
        const Layout layout = layoutFor(d);
        const auto params = paramsFor(d);
        QCOMPARE(cellsOfKind<NumberCell>(layout) - params.blankNumbersMax, spareNumbers);
        QCOMPARE(cellsOfKind<OperatorCell>(layout) - params.blankOpsMax, spareOperators);
    }
    void aSetResultComesWithItsOperands_data()
    {
        QTest::addColumn<int>("difficulty");
        QTest::addColumn<int>("sharedResults");
        QTest::newRow("easy") << static_cast<int>(Difficulty::Easy) << 0;
        QTest::newRow("medium") << static_cast<int>(Difficulty::Medium) << 0;
        QTest::newRow("hard") << static_cast<int>(Difficulty::Hard) << 1;
        QTest::newRow("very hard") << static_cast<int>(Difficulty::VeryHard) << 1;
    }
    // The generator only picks the operator for a result that is already set.
    void aSetResultComesWithItsOperands()
    {
        QFETCH(int, difficulty);
        QFETCH(int, sharedResults);
        const Layout layout = layoutFor(Difficulty(difficulty));
        std::set<int> setCells;
        int shared = 0;
        for (const Equation &eq : layout.equations) {
            if (setCells.contains(eq.result())) {
                ++shared;
                QVERIFY(setCells.contains(eq.a()) && setCells.contains(eq.b()));
            }
            setCells.insert({eq.a(), eq.b(), eq.result()});
        }
        QCOMPARE(shared, sharedResults);
    }
};

QTEST_APPLESS_MAIN(LayoutsTest)
#include "layoutstest.moc"
