/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "generatorprovider.h"
#include <QSignalSpy>
#include <QTest>
#include <QThread>

using namespace KrossMath;

class ProviderTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void deliversPuzzleOnMainThread()
    {
        GeneratorProvider provider;
        QSignalSpy readySpy(&provider, &PuzzleProvider::puzzleReady);
        QSignalSpy failSpy(&provider, &PuzzleProvider::generationFailed);
        QThread *emittedOn = nullptr;
        // Direct, so the slot runs on whichever thread emits.
        connect(
            &provider,
            &PuzzleProvider::puzzleReady,
            this,
            [&emittedOn] {
                emittedOn = QThread::currentThread();
            },
            Qt::DirectConnection);
        provider.requestPuzzle(Difficulty::Easy);
        QTRY_COMPARE_WITH_TIMEOUT(readySpy.count(), 1, 30000);
        QCOMPARE(failSpy.count(), 0);
        QCOMPARE(emittedOn, QThread::currentThread());
        const auto puzzle = readySpy.first().first().value<Puzzle>();
        QVERIFY(puzzle.isValid());
        QCOMPARE(puzzle.difficulty, Difficulty::Easy);
    }
    void cancelDropsRequestSilently()
    {
        GeneratorProvider provider;
        QSignalSpy readySpy(&provider, &PuzzleProvider::puzzleReady);
        QSignalSpy failSpy(&provider, &PuzzleProvider::generationFailed);
        provider.requestPuzzle(Difficulty::VeryHard);
        provider.cancel();
        QTest::qWait(500);
        QCOMPARE(readySpy.count() + failSpy.count(), 0);
    }

    void supersededRequestDeliversOnlyLatest()
    {
        GeneratorProvider provider;
        QSignalSpy readySpy(&provider, &PuzzleProvider::puzzleReady);
        QSignalSpy failSpy(&provider, &PuzzleProvider::generationFailed);
        provider.requestPuzzle(Difficulty::Medium);
        provider.requestPuzzle(Difficulty::Easy);
        QTRY_COMPARE_WITH_TIMEOUT(readySpy.count(), 1, 30000);
        QTest::qWait(200); // a superseded result would surface here
        QCOMPARE(readySpy.count(), 1);
        QCOMPARE(failSpy.count(), 0);
        QCOMPARE(readySpy.first().first().value<Puzzle>().difficulty, Difficulty::Easy);
    }
};

QTEST_GUILESS_MAIN(ProviderTest)
#include "providertest.moc"
