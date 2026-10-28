/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gamesession.h"
#include "sessionstore.h"
#include "testpuzzles.h"
#include <KGameClock>
#include <KSharedConfig>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <limits>

using namespace KrossMath;
using namespace KrossMathTest;

/// Sets the game time without waiting for it.
static void setElapsed(GameSession &session, uint seconds)
{
    session.findChild<KGameClock *>()->setTime(seconds);
}

class GameSessionTest : public QObject
{
    Q_OBJECT

    using Fixture = SessionFixture;

    /// One wrong tile, then a hint: decoyRow() is won at 9 s with 20 s of penalty.
    static bool winWithOneErrorAndOneHint(GameSession &session)
    {
        setElapsed(session, 9);
        return session.place(2, 1) && session.clearCell(2) && session.hint(2);
    }

private Q_SLOTS:
    void aHintReplacesAWrongTileAndIsCharged()
    {
        RunningSession f(twoBlankRow());
        QVERIFY(f.session.place(2, 2)); // "5", the wrong tile, by hand
        QVERIFY(f.session.hint(2)); // replaces it with "4"
        QCOMPARE(f.session.hintsUsed(), 1);
        QVERIFY(f.session.penaltySeconds() > 0);
        QVERIFY(f.session.position().matchesSolution(2));
        // Cell 0 is still blank, so the game is still running.
        QCOMPARE(f.session.state(), GameSession::State::Running);
    }
    // A cell that needs no help passes the hint to the first one that does.
    void aHintOnARightOrGivenCellHelpsAnother()
    {
        RunningSession f(twoBlankRow());
        QVERIFY(f.session.hint(1)); // the given "+"
        QVERIFY(f.session.position().matchesSolution(0));
        QVERIFY(f.session.hint(0)); // now right, so cell 2 gets it
        QCOMPARE(f.session.hintsUsed(), 2);
        QCOMPARE(f.session.state(), GameSession::State::Won);
    }
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }
    void newGameRuns()
    {
        Fixture f(decoyRow());
        QCOMPARE(f.session.state(), GameSession::State::Idle);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.session.state(), GameSession::State::Running); // canned provider is synchronous
        QCOMPARE(f.session.elapsedSeconds(), 0);
    }
    void newGameForgetsTheHintsAndErrorsAtOnce()
    {
        RunningSession f;
        QVERIFY(winWithOneErrorAndOneHint(f.session));
        QCOMPARE(f.session.hintsUsed(), 1);
        QCOMPARE(f.session.errorsMade(), 1);
        QCOMPARE(f.session.penaltySeconds(), 20);
        QCOMPARE(f.session.elapsedSeconds(), 9);

        f.provider.setHold(true);
        QSignalSpy penaltySpy(&f.session, &GameSession::penaltySecondsChanged);
        QSignalSpy elapsedSpy(&f.session, &GameSession::elapsedSecondsChanged);
        f.session.newGame(Difficulty::Medium);
        QCOMPARE(f.session.state(), GameSession::State::Generating);
        QCOMPARE(f.session.hintsUsed(), 0);
        QCOMPARE(f.session.errorsMade(), 0);
        QCOMPARE(f.session.penaltySeconds(), 0);
        QCOMPARE(f.session.elapsedSeconds(), 0);
        QCOMPARE(penaltySpy.count(), 1);
        QCOMPARE(elapsedSpy.count(), 1);
        QVERIFY(f.provider.release());
        QCOMPARE(f.session.state(), GameSession::State::Running);
    }
    void wrongTileCountsErrorAndWinScores()
    {
        RunningSession f;
        QSignalSpy wonSpy(&f.session, &GameSession::won);
        QSignalSpy errorMarkSpy(&f.session, &GameSession::cellErrorChanged);

        setElapsed(f.session, 100);
        QCOMPARE(f.session.elapsedSeconds(), 100);
        QVERIFY(f.session.place(2, 1)); // tile "5" — wrong
        QCOMPARE(f.session.errorsMade(), 1);
        QCOMPARE(errorMarkSpy.count(), 1);
        QCOMPARE(f.session.penaltySeconds(), 5);
        f.session.clearCell(2);
        QVERIFY(f.session.place(2, 0)); // tile "4" — right
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QCOMPARE(wonSpy.count(), 1);
        QCOMPARE(wonSpy.first().first().toInt(), 105); // 100 + 1 error × 5
    }
    // An empty config file of its own, so other tests' settings cannot leak in.
    void wrongTilesAreHighlightedUntilThePlayerSaysOtherwise()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KrossMathSettings fresh;
        fresh.setSharedConfig(KSharedConfig::openConfig(dir.filePath(QStringLiteral("krossmathrc"))));
        fresh.read();
        // The compiled-in default.
        QCOMPARE(fresh.errorCheck(), true);
    }
    void errorCheckOffMakesNoPenalty()
    {
        RunningSession f(decoyRow(), false);
        QSignalSpy mistakesSpy(&f.session, &GameSession::filledWithMistakes);
        QVERIFY(f.session.place(2, 1)); // wrong tile, silently accepted
        QCOMPARE(f.session.errorsMade(), 0);
        QCOMPARE(mistakesSpy.count(), 1); // board complete but wrong
        QCOMPARE(f.session.state(), GameSession::State::Running);
    }
    void changingTheErrorCheckMarksThePlacedTilesAgain()
    {
        RunningSession f(twoBlankRow(), false);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        f.settings.setSharedConfig(KSharedConfig::openConfig(dir.filePath(QStringLiteral("krossmathrc"))));
        f.settings.setErrorCheck(true);
        f.settings.save();
        QVERIFY2(f.session.scoreEligible(), "no placed tile was checked");
        f.settings.setErrorCheck(false);
        f.settings.save();
        QVERIFY(f.session.place(2, 2)); // "5", wrong and not marked
        QSignalSpy marks(&f.session, &GameSession::cellErrorChanged);
        f.settings.setErrorCheck(true);
        f.settings.save();
        QVERIFY(f.session.position().hasError(2));
        QVERIFY(!f.session.position().hasError(0)); // empty
        QCOMPARE(marks.count(), 1);
        QVERIFY(!f.session.scoreEligible());
        f.settings.setErrorCheck(false);
        f.settings.save();
        QVERIFY(!f.session.position().hasError(2));
        QCOMPARE(marks.count(), 2);
        f.settings.setErrorCheck(true);
        f.settings.save();
        QCOMPARE(f.session.errorsMade(), 0); // marking is free, however often
    }
    // Two blanks, so the placement below does not win.
    void clearingAnEmptyCellReportsNothingChanged()
    {
        RunningSession f(exactPoolRow());
        QVERIFY2(!f.session.clearCell(0), "an empty cell held nothing to take back");
        QVERIFY(f.session.place(0, 0)); // the "3" into the cell wanting 3
        QVERIFY2(f.session.clearCell(0), "a filled cell reports the board changed");
    }
    void hintPlacesCorrectTile()
    {
        RunningSession f;
        QSignalSpy wonSpy(&f.session, &GameSession::won);
        setElapsed(f.session, 10);
        QVERIFY(f.session.hint(2));
        QCOMPARE(f.session.hintsUsed(), 1);
        QCOMPARE(f.session.penaltySeconds(), 15);
        QCOMPARE(wonSpy.count(), 1);
        QCOMPARE(wonSpy.first().first().toInt(), 25); // 10 + 15
    }
    void aHintTakesItsTileBackFromAWrongCell()
    {
        RunningSession f(exactPoolRow());
        QVERIFY(f.session.place(0, 1)); // tile "4" into the cell wanting 3
        QVERIFY(f.session.place(2, 0)); // tile "3" into the cell wanting 4

        QVERIFY(f.session.hint(2)); // the only "4" is in cell 0
        QCOMPARE(f.session.hintsUsed(), 1);
        QVERIFY(f.session.position().matchesSolution(2));
        QVERIFY(f.session.position().isEmpty(0));
        QVERIFY(!f.session.position().isUsed(0));
    }
    void pauseFreezesClock()
    {
        RunningSession f;
        setElapsed(f.session, 10);
        f.session.togglePause();
        QCOMPARE(f.session.state(), GameSession::State::Paused);
        QTest::qWait(1200); // longer than the 1 s tick interval
        QCOMPARE(f.session.elapsedSeconds(), 10);
        f.session.togglePause();
        QTRY_COMPARE(f.session.elapsedSeconds(), 11);
    }
    // Pausing more often than the clock ticks must not stop the time.
    void quickPausesKeepTheClockGoing()
    {
        RunningSession f;
        for (int i = 0; i < 6; ++i) {
            QTest::qWait(400);
            f.session.togglePause();
            f.session.togglePause();
        }
        QVERIFY(f.session.elapsedSeconds() >= 2);
    }
    void theSecondCarriedOverAPauseCounts()
    {
        RunningSession f;
        QTest::qWait(600);
        f.session.togglePause();
        f.session.togglePause();
        QTest::qWait(600);
        QVERIFY(f.session.captureState().elapsedSeconds >= 1);
        QVERIFY(f.session.place(2, 0)); // wins
        QVERIFY(f.session.elapsedSeconds() >= 1);
    }
    void captureRestoreRoundTrip()
    {
        RunningSession f;
        setElapsed(f.session, 30);
        QVERIFY(f.session.place(2, 1)); // wrong tile placed
        const SessionState saved = f.session.captureState();
        QCOMPARE(saved.puzzle, decoyRow());
        QCOMPARE(saved.placements.size(), 1);
        QCOMPARE(saved.errors, 1);

        // A provider with another puzzle, held, so a request would leave the game generating.
        Fixture g(row());
        g.provider.setHold(true);
        QSignalSpy stateSpy(&g.session, &GameSession::stateChanged);
        g.session.restoreState(saved);
        QCOMPARE(g.session.state(), GameSession::State::Running);
        QCOMPARE(stateSpy.count(), 1); // straight there, never Generating
        QVERIFY2(!g.provider.release(), "the saved puzzle must not be asked for");
        QCOMPARE(g.session.position().puzzle(), decoyRow());
        QCOMPARE(g.session.elapsedSeconds(), 30);
        QCOMPARE(g.session.errorsMade(), 1);
        QVERIFY(!g.session.position().isEmpty(2));
        QVERIFY(g.session.position().isUsed(1));
    }
    // Only a count shows it, since a second emission leaves the state right.
    void restoringASaveEmitsPositionResetOnce()
    {
        RunningSession f;
        setElapsed(f.session, 30);
        QVERIFY(f.session.place(2, 1)); // wrong tile placed
        const SessionState saved = f.session.captureState();

        Fixture g(decoyRow());
        QSignalSpy resetSpy(&g.session, &GameSession::positionReset);
        g.session.restoreState(saved);
        QCOMPARE(resetSpy.count(), 1);
        // And the replay has happened by the time it fires.
        QVERIFY(!g.session.position().isEmpty(2));
    }
    void restoreOfSolvedSaveWins()
    {
        RunningSession f;
        setElapsed(f.session, 20);
        QVERIFY(f.session.place(2, 0)); // correct tile — game won
        QCOMPARE(f.session.state(), GameSession::State::Won);
        const SessionState saved = f.session.captureState();
        QCOMPARE(saved.elapsedSeconds, 20);

        Fixture g(decoyRow());
        QSignalSpy wonSpy(&g.session, &GameSession::won);
        g.session.restoreState(saved);
        QCOMPARE(g.session.state(), GameSession::State::Won);
        QCOMPARE(wonSpy.count(), 1);
        QCOMPARE(wonSpy.first().first().toInt(), 20);
    }
    // Invalid placements are dropped without using tiles; the rest restores.
    void restoreSkipsInvalidPlacements()
    {
        SessionState state = saveOf(decoyRow());
        state.elapsedSeconds = 5;
        state.placements = {{.cellIndex = 2, .tileIndex = 99}, {.cellIndex = -1, .tileIndex = 1}};
        Fixture g(decoyRow());
        g.session.restoreState(state);
        QCOMPARE(g.session.state(), GameSession::State::Running);
        QCOMPARE(g.session.elapsedSeconds(), 5);
        QVERIFY(g.session.position().isEmpty(2)); // tile 99 does not exist
        QVERIFY(!g.session.position().isUsed(1)); // cell -1 rejected, tile kept free
    }
    void failedGenerationStopsTick()
    {
        RunningSession f;
        setElapsed(f.session, 120);
        QCOMPARE(f.session.elapsedSeconds(), 120);

        f.provider.setFailNextRequest(true);
        QSignalSpy elapsedSpy(&f.session, &GameSession::elapsedSecondsChanged);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.session.state(), GameSession::State::Idle);
        QCOMPARE(f.session.elapsedSeconds(), 0); // stale time cleared
        QCOMPARE(elapsedSpy.count(), 2); // once for newGame()'s reset, once for the failure's

        QTest::qWait(1200); // longer than the 1 s tick interval
        QCOMPARE(elapsedSpy.count(), 2); // nothing more from a surviving tick
    }
    // The status bar reads these directly.
    void failedGenerationClearsPreviousGame()
    {
        RunningSession f;
        QVERIFY(winWithOneErrorAndOneHint(f.session));
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QCOMPARE(f.session.elapsedSeconds(), 9);
        QCOMPARE(f.session.penaltySeconds(), 20);

        f.provider.setFailNextRequest(true);
        QSignalSpy penaltySpy(&f.session, &GameSession::penaltySecondsChanged);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.session.state(), GameSession::State::Idle);
        QCOMPARE(f.session.elapsedSeconds(), 0);
        QCOMPARE(f.session.penaltySeconds(), 0);
        QCOMPARE(f.session.hintsUsed(), 0);
        QCOMPARE(f.session.errorsMade(), 0);
        QCOMPARE(penaltySpy.count(), 2); // newGame() says so at once, the failure says so again
    }
    void failedGenerationClearsTheBoard()
    {
        RunningSession f;
        QCOMPARE(f.session.position().cellCount(), 5);
        f.provider.setHold(true);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.session.state(), GameSession::State::Generating);
        QSignalSpy resetSpy(&f.session, &GameSession::positionReset);
        // The board is already empty when Idle is announced.
        int cellsOnIdle = -1;
        connect(&f.session, &GameSession::stateChanged, &f.session, [&f, &cellsOnIdle] {
            if (f.session.state() == GameSession::State::Idle) {
                cellsOnIdle = f.session.position().cellCount();
            }
        });
        QVERIFY(f.provider.releaseFailure());
        QCOMPARE(f.session.state(), GameSession::State::Idle);
        QCOMPARE(cellsOnIdle, 0);
        QCOMPARE(f.session.position().cellCount(), 0);
        QVERIFY(f.session.position().blankCells().isEmpty());
        QCOMPARE(resetSpy.count(), 1);
        // The empty puzzle's default.
        QCOMPARE(f.session.position().puzzle().difficulty, Difficulty::Easy);
    }
    // Restart must emit positionReset so listeners drop their state.
    void restartReplaysTheSamePuzzleFromZero()
    {
        RunningSession f;
        QSignalSpy resetSpy(&f.session, &GameSession::positionReset);
        setElapsed(f.session, 42);
        QVERIFY(f.session.place(2, 1)); // the decoy 5: one error, +5 s
        QCOMPARE(f.session.errorsMade(), 1);
        QVERIFY(f.session.position().hasError(2));

        // Counters are reset before positionReset; -1 also catches a handler that never runs.
        int errorsAtReset = -1;
        bool eligibleAtReset = true;
        connect(&f.session, &GameSession::positionReset, &f.session, [&] {
            errorsAtReset = f.session.errorsMade();
            eligibleAtReset = f.session.scoreEligible();
        });

        f.session.restart();
        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(errorsAtReset, 0);
        QVERIFY(!eligibleAtReset);
        QCOMPARE(f.session.state(), GameSession::State::Running);
        QCOMPARE(f.session.elapsedSeconds(), 0);
        QCOMPARE(f.session.penaltySeconds(), 0);
        QCOMPARE(f.session.hintsUsed(), 0);
        QCOMPARE(f.session.errorsMade(), 0);
        QVERIFY(f.session.position().isEmpty(2));
        QVERIFY(!f.session.position().isUsed(1));
        QVERIFY(!f.session.position().hasError(2));
        // The same puzzle; the provider was not asked for a new one.
        QCOMPARE(f.session.position().puzzle(), decoyRow());
        QCOMPARE(f.session.position().puzzle().difficulty, Difficulty::Easy);
    }
    // On the one-blank fixture, only a won board shows the hint count reset.
    void restartFromAWonBoardClearsTheHintCount()
    {
        RunningSession f;
        setElapsed(f.session, 12);
        QVERIFY(f.session.hint(2)); // reveals the only blank, and so wins the game
        QCOMPARE(f.session.hintsUsed(), 1);
        QCOMPARE(f.session.penaltySeconds(), 15);
        QCOMPARE(f.session.state(), GameSession::State::Won);

        // The state differs before and after here, so this shows the order.
        auto stateAtReset = GameSession::State::Idle;
        int hintsAtReset = -1;
        connect(&f.session, &GameSession::positionReset, &f.session, [&] {
            stateAtReset = f.session.state();
            hintsAtReset = f.session.hintsUsed();
        });

        f.session.restart();
        QCOMPARE(stateAtReset, GameSession::State::Running);
        QCOMPARE(hintsAtReset, 0);
        QCOMPARE(f.session.state(), GameSession::State::Running);
        QCOMPARE(f.session.hintsUsed(), 0);
        QCOMPARE(f.session.penaltySeconds(), 0);
        QCOMPARE(f.session.elapsedSeconds(), 0);
        QVERIFY(f.session.position().isEmpty(2));
        QTRY_COMPARE(f.session.elapsedSeconds(), 1); // the clock stopped at the win runs again
    }
    void restartIsLegalOnlyWhereThereIsAPuzzle()
    {
        Fixture idle(decoyRow());
        QCOMPARE(idle.session.state(), GameSession::State::Idle);
        idle.session.restart();
        QCOMPARE(idle.session.state(), GameSession::State::Idle);
        QCOMPARE(idle.session.elapsedSeconds(), 0);

        RunningSession paused;
        paused.session.togglePause();
        QCOMPARE(paused.session.state(), GameSession::State::Paused);
        paused.session.restart();
        QCOMPARE(paused.session.state(), GameSession::State::Running);

        RunningSession won;
        setElapsed(won.session, 8);
        QVERIFY(won.session.place(2, 0)); // the right tile: the board is solved
        QCOMPARE(won.session.state(), GameSession::State::Won);
        won.session.restart();
        QCOMPARE(won.session.state(), GameSession::State::Running);
        QCOMPARE(won.session.elapsedSeconds(), 0);
        QVERIFY(won.session.position().isEmpty(2));
    }
    // A hint reveals a cell's answer, so a replay could be played from memory.
    void restartMakesTheGameIneligibleForTheTable()
    {
        RunningSession f;
        QVERIFY(f.session.scoreEligible());

        f.session.restart();
        QVERIFY(!f.session.scoreEligible());

        f.session.restart(); // still ineligible
        QVERIFY(!f.session.scoreEligible());

        f.session.newGame(Difficulty::Easy); // a fresh start scores again
        QVERIFY(f.session.scoreEligible());
    }
    void scoreEligibilitySurvivesCaptureAndRestore()
    {
        RunningSession f;
        f.session.restart();
        setElapsed(f.session, 7);
        const SessionState saved = f.session.captureState();
        QVERIFY(!saved.scoreEligible);

        Fixture g(decoyRow());
        QVERIFY(g.session.scoreEligible()); // eligible until the save says otherwise
        g.session.restoreState(saved);
        QCOMPARE(g.session.state(), GameSession::State::Running);
        QVERIFY(!g.session.scoreEligible());
    }
    void turningTheErrorCheckOnSinceTheSaveEndsScoring()
    {
        RunningSession f(decoyRow(), false);
        QVERIFY(f.session.place(2, 1)); // wrong and not marked
        const SessionState saved = f.session.captureState();

        Fixture g(decoyRow());
        g.session.restoreState(saved);
        QVERIFY(g.session.position().hasError(2));
        QCOMPARE(g.session.errorsMade(), 0);
        QVERIFY(!g.session.scoreEligible());
    }
    // The load check does not stop errors from growing afterwards.
    void livePenaltyDoesNotOverflowPastTheLoadTimeBound()
    {
        SessionState state = saveOf(exactPoolRow());
        // Just inside the load check.
        state.errors = 429496729;
        SessionStore store(KSharedConfig::openConfig(QStringLiteral("gamesessiontest"), KConfig::SimpleConfig));
        store.save(state);
        QVERIFY(store.load().has_value());

        Fixture f(exactPoolRow());
        QSignalSpy wonSpy(&f.session, &GameSession::won);
        f.session.restoreState(state);
        QCOMPARE(f.session.state(), GameSession::State::Running);
        QCOMPARE(f.session.errorsMade(), 429496729);

        // One more wrong tile takes the penalty past INT_MAX.
        QVERIFY(f.session.place(2, 0)); // the 3 where the 4 goes, one more error
        QCOMPARE(f.session.errorsMade(), 429496730);
        QCOMPARE(f.session.penaltySeconds(), std::numeric_limits<int>::max());

        // The score reported by won() must be clamped too.
        QVERIFY(f.session.clearCell(2));
        QVERIFY(f.session.place(2, 1));
        QVERIFY(f.session.place(0, 0)); // both right now
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QCOMPARE(wonSpy.count(), 1);
        QCOMPARE(wonSpy.first().first().toInt(), std::numeric_limits<int>::max());
    }
    // A save just inside the load check, then the clock keeps going.
    void elapsedSecondsDoesNotWrapPastTheLoadTimeBound()
    {
        SessionState state = saveOf(row());
        state.elapsedSeconds = std::numeric_limits<int>::max();
        SessionStore store(KSharedConfig::openConfig(QStringLiteral("gamesessiontest"), KConfig::SimpleConfig));
        store.save(state);
        QVERIFY(store.load().has_value());

        Fixture f(row());
        QSignalSpy wonSpy(&f.session, &GameSession::won);
        f.session.restoreState(state);
        QCOMPARE(f.session.state(), GameSession::State::Running);
        QCOMPARE(f.session.elapsedSeconds(), std::numeric_limits<int>::max());

        // One more second takes the clock past INT_MAX.
        setElapsed(f.session, uint(std::numeric_limits<int>::max()) + 1);
        QVERIFY(f.session.elapsedSeconds() >= 0);
        QCOMPARE(f.session.elapsedSeconds(), std::numeric_limits<int>::max());

        // The final score must not wrap to a negative number.
        QVERIFY(f.session.place(2, 0)); // the actual solution, 4
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QCOMPARE(wonSpy.count(), 1);
        const int score = wonSpy.first().first().toInt();
        QVERIFY(score >= 0);
        QCOMPARE(score, std::numeric_limits<int>::max());
    }
};

QTEST_GUILESS_MAIN(GameSessionTest)
#include "gamesessiontest.moc"
