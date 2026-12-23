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

        const auto veryHard = paramsFor(Difficulty::VeryHard);
        QCOMPARE(veryHard.maxValue, 99);
        QCOMPARE(veryHard.allowedOps, (QList<Op>{Op::Add, Op::Sub, Op::Mul, Op::Div}));
        QCOMPARE(veryHard.opWeights, (QList<int>{2, 2, 3, 3}));
        QCOMPARE(veryHard.blankNumbersMin, 7);
        QCOMPARE(veryHard.blankNumbersMax, 8);
        QCOMPARE(veryHard.blankOpsMin, 2);
        QCOMPARE(veryHard.blankOpsMax, 3);
    }
    void everyOperatorHasAWeight()
    {
        for (const Difficulty difficulty : {Difficulty::Easy, Difficulty::Medium, Difficulty::Hard, Difficulty::VeryHard}) {
            const auto params = paramsFor(difficulty);
            QCOMPARE(params.opWeights.size(), params.allowedOps.size());
            for (const int weight : params.opWeights) {
                QVERIFY(weight >= 1);
            }
        }
    }
    void blankCountsAreRanges()
    {
        // The generator draws the blank counts from these ranges.
        for (const Difficulty difficulty : {Difficulty::Easy, Difficulty::Medium, Difficulty::Hard, Difficulty::VeryHard}) {
            const auto params = paramsFor(difficulty);
            QVERIFY(0 <= params.blankNumbersMin && params.blankNumbersMin <= params.blankNumbersMax);
            QVERIFY(0 <= params.blankOpsMin && params.blankOpsMin <= params.blankOpsMax);
        }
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
        QVERIFY(!decoyRow().isValid());
    }
    void noBlanksFails()
    {
        QVERIFY(!givenRow(3, Op::Add, 4, 7).isValid());
    }
    void numberOutsideTheLevelFails()
    {
        auto high = row();
        high.grid[0] = Cell(NumberCell{.value = 8, .given = true});
        high.grid[4] = Cell(NumberCell{.value = 12, .given = true}); // above Easy's 10
        QVERIFY(!high.isValid());
        auto low = row();
        low.grid[0] = Cell(NumberCell{.value = 0, .given = true});
        low.grid[4] = Cell(NumberCell{.value = 4, .given = true}); // below Easy's 1
        QVERIFY(!low.isValid());
    }
};

QTEST_APPLESS_MAIN(ValueTypesTest)
#include "valuetypestest.moc"
