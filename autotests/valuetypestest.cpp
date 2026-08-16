/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "puzzle.h"
#include "testpuzzles.h"
#include <QTest>

using namespace KrossMath;
using namespace KrossMathTest;

class ValueTypesTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void difficultyParamsMatchTable()
    {
        const auto easy = paramsFor(Difficulty::Easy);
        QCOMPARE(easy.minValue, 1);
        QCOMPARE(easy.maxValue, 10);
        QCOMPARE(easy.allowedOps, (QList<Op>{Op::Add, Op::Sub}));
        QCOMPARE(easy.opWeights, (QList<int>{1, 1}));
        QCOMPARE(easy.blankNumbersMin, 3);
        QCOMPARE(easy.blankNumbersMax, 3);
        QCOMPARE(easy.blankOpsMax, 0);

        const auto expert = paramsFor(Difficulty::Expert);
        QCOMPARE(expert.maxValue, 99);
        QCOMPARE(expert.allowedOps, (QList<Op>{Op::Add, Op::Sub, Op::Mul, Op::Div}));
        QCOMPARE(expert.opWeights, (QList<int>{2, 2, 3, 3}));
        QCOMPARE(expert.blankNumbersMin, 7);
        QCOMPARE(expert.blankNumbersMax, 8);
        QCOMPARE(expert.blankOpsMin, 2);
        QCOMPARE(expert.blankOpsMax, 3);
    }
    void opCharCovers()
    {
        QCOMPARE(opChar(Op::Add), QLatin1Char('+'));
        QCOMPARE(opChar(Op::Mul), QChar(0x00D7));
    }
    void validPuzzlePasses()
    {
        QVERIFY(row().isValid());
    }
    void brokenEquationFails()
    {
        auto p = row();
        p.grid[4] = Cell(NumberCell{.value = 8, .given = true}); // 3 + 4 != 8
        QVERIFY(!p.isValid());
    }
    void poolMismatchFails()
    {
        auto p = row();
        p.pool = {Tile::fromNumber(5)}; // blank's value is 4
        QVERIFY(!p.isValid());
    }
    void poolSizeMismatchFails()
    {
        auto p = row();
        p.pool.clear();
        QVERIFY(!p.isValid());
    }
};

QTEST_APPLESS_MAIN(ValueTypesTest)
#include "valuetypestest.moc"
