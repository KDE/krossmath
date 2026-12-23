/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "difficultymapping.h"
#include <QTest>

using namespace KrossMath;

class DifficultyMappingTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void everyDifficultyRoundTrips()
    {
        const QList<Difficulty> all{Difficulty::Easy, Difficulty::Medium, Difficulty::Hard, Difficulty::VeryHard};
        for (Difficulty difficulty : all) {
            QCOMPARE(difficultyFor(standardLevelFor(difficulty)), difficulty);
        }
    }
    void hardnessIncreasesWithDifficulty()
    {
        QVERIFY(standardLevelFor(Difficulty::Easy) < standardLevelFor(Difficulty::Medium));
        QVERIFY(standardLevelFor(Difficulty::Medium) < standardLevelFor(Difficulty::Hard));
        QVERIFY(standardLevelFor(Difficulty::Hard) < standardLevelFor(Difficulty::VeryHard));
    }
    void unknownLevelsFallBackToEasy()
    {
        QCOMPARE(difficultyFor(KGameDifficultyLevel::Impossible), Difficulty::Easy);
        QCOMPARE(difficultyFor(KGameDifficultyLevel::Custom), Difficulty::Easy);
    }
};

QTEST_MAIN(DifficultyMappingTest)
#include "difficultymappingtest.moc"
