/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gametext.h"
#include <QTest>
#include <limits>

using namespace KrossMath;

class GameTextTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // Pinned to what KFormat prints in English.
    void durationsGrowAnHourFieldOnlyWhenThereIsOne()
    {
        QCOMPARE(formatDuration(0), QStringLiteral("0:00"));
        QCOMPARE(formatDuration(9), QStringLiteral("0:09"));
        QCOMPARE(formatDuration(61), QStringLiteral("1:01"));
        QCOMPARE(formatDuration(3599), QStringLiteral("59:59"));
        QCOMPARE(formatDuration(3600), QStringLiteral("1:00:00"));
        QCOMPARE(formatDuration(3661), QStringLiteral("1:01:01"));
        // A negative reading shows as zero.
        QCOMPARE(formatDuration(-1), QStringLiteral("0:00"));
    }
    void aVeryLongGameCountsItsHours()
    {
        QCOMPARE(formatDuration(86399), QStringLiteral("23:59:59"));
        QCOMPARE(formatDuration(86400), QStringLiteral("24:00:00"));
        QCOMPARE(formatDuration(200000), QStringLiteral("55:33:20"));
        QCOMPARE(formatDuration(359999), QStringLiteral("99:59:59"));
        QCOMPARE(formatDuration(std::numeric_limits<int>::max()), QStringLiteral("596523:14:07"));
    }
    void thePenaltyIsSilentUntilThereIsOne()
    {
        QVERIFY(penaltyText(0).isEmpty());
        QVERIFY(penaltyText(-5).isEmpty());
        // With the sign, or it reads as elapsed time.
        QVERIFY(penaltyText(5).contains(QStringLiteral("+5")));
        // Comparing the texts proves nothing: the numbers alone make them differ.
        QVERIFY(penaltyText(2).contains(QStringLiteral("seconds")));
        QVERIFY(!penaltyText(1).contains(QStringLiteral("seconds")));
    }
    // Each comparison changes exactly one input.
    void theResultCarriesEveryNumberItPromises()
    {
        const QString text = resultText(150, 2, 3, 195, true, 0);
        QVERIFY(text.contains(formatDuration(150)));
        QVERIFY(text.contains(formatDuration(195)));
        QVERIFY(resultText(151, 2, 3, 195, true, 0) != text); // elapsed alone
        QVERIFY(resultText(150, 1, 3, 195, true, 0) != text); // hints alone
        QVERIFY(resultText(150, 2, 4, 195, true, 0) != text); // errors alone
        QVERIFY(resultText(150, 2, 3, 196, true, 0) != text); // score alone
        // Plural forms here too.
        const QString one = resultText(150, 1, 1, 170, true, 1);
        QVERIFY(one.contains(QStringLiteral("1 hint used")));
        QVERIFY(one.contains(QStringLiteral("1 mistake made")));
        // Positions are checked, not just the count.
        const QStringList block = one.split(QLatin1Char('\n'));
        QCOMPARE(block.size(), 5);
        QVERIFY(block.at(0).startsWith(QStringLiteral("Solved in")));
        QVERIFY(block.at(3).startsWith(QStringLiteral("Final score")));
        QVERIFY(block.at(4).contains(QStringLiteral("high score table")));
    }
    // Both times render without a zero, so any "0" is a count that should be absent.
    void aCleanSolveIsSilentAboutWhatItDidNotCost()
    {
        const QString clean = resultText(74, 0, 0, 74, true, 0);
        const QString oneHint = resultText(74, 1, 0, 89, true, 0);
        QVERIFY(clean.contains(formatDuration(74)));
        // Only the lengths show a hint line that is missing for one hint.
        QVERIFY(clean.length() < oneHint.length());
        QVERIFY(!clean.contains(QStringLiteral("0")));
    }
    void aGameThatDoesNotCountSaysSo()
    {
        const QString eligible = resultText(60, 0, 0, 60, true, 0);
        const QString replayed = resultText(60, 0, 0, 60, false, 0);
        QVERIFY(replayed != eligible);
        QVERIFY(replayed.length() > eligible.length()); // it says one thing more
    }
    void aPlacingScoreSaysWhereItLanded()
    {
        const QString placed = resultText(60, 0, 0, 60, true, 1);
        const QString unplaced = resultText(60, 0, 0, 60, true, 0);
        QVERIFY(placed != unplaced);
        QVERIFY(placed.length() > unplaced.length());
        QCOMPARE(resultText(60, 0, 0, 60, false, 1), resultText(60, 0, 0, 60, false, 0));
    }
};

QTEST_MAIN(GameTextTest)
#include "gametexttest.moc"
