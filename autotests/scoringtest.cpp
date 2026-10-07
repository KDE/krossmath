/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "scoring.h"
#include <QTest>
#include <limits>

using namespace KrossMath;

class ScoringTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void formulaIsStable()
    {
        QCOMPARE(Scoring::score(100, 0, 0), 100);
        QCOMPARE(Scoring::score(100, 2, 3), 100 + 30 + 15);
        QCOMPARE(Scoring::score(0, 1, 1), 20);
    }
    void penaltySaturatesRatherThanOverflowing()
    {
        // Each factor alone overflows int.
        QCOMPARE(Scoring::penalty(std::numeric_limits<int>::max(), 0), std::numeric_limits<int>::max());
        QCOMPARE(Scoring::penalty(0, std::numeric_limits<int>::max()), std::numeric_limits<int>::max());
        // Both at once.
        QCOMPARE(Scoring::penalty(std::numeric_limits<int>::max(), std::numeric_limits<int>::max()), std::numeric_limits<int>::max());
    }
    void scoreSaturatesRatherThanOverflowing()
    {
        // Neither term overflows alone; their sum does.
        QCOMPARE(Scoring::score(2147483640, 1, 1), std::numeric_limits<int>::max());
        QCOMPARE(Scoring::score(std::numeric_limits<int>::max(), std::numeric_limits<int>::max(), std::numeric_limits<int>::max()),
                 std::numeric_limits<int>::max());
    }
};

QTEST_GUILESS_MAIN(ScoringTest)
#include "scoringtest.moc"
