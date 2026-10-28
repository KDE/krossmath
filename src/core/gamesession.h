/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "gameposition.h"
#include "puzzleprovider.h"
#include "sessionstate.h"
#include <QElapsedTimer>

class KGameClock;
class KrossMathSettings;

namespace KrossMath
{

/// One game: the position, the clock and the counters.
class GameSession : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
public:
    enum class State {
        Idle,
        Generating,
        Running,
        Paused,
        Won,
    };
    Q_ENUM(State)

    /// Does not take ownership; the arguments must outlive the session.
    GameSession(PuzzleProvider *provider, KrossMathSettings *settings, QObject *parent = nullptr);

    [[nodiscard]] State state() const;
    [[nodiscard]] int elapsedSeconds() const;
    [[nodiscard]] int penaltySeconds() const;
    [[nodiscard]] int hintsUsed() const;
    /// Never decreases: taking a wrong tile back keeps its penalty.
    [[nodiscard]] int errorsMade() const;
    [[nodiscard]] bool scoreEligible() const;
    [[nodiscard]] const GamePosition &position() const;
    /// Running or paused.
    [[nodiscard]] bool inProgress() const;
    [[nodiscard]] bool canRestart() const;

    void newGame(KrossMath::Difficulty difficulty);
    bool place(int cellIndex, int tileIndex);
    bool clearCell(int cellIndex);
    /// Puts the right tile in @p cellIndex, or in the first cell not right yet if that one is.
    bool hint(int cellIndex);
    void togglePause();
    /// Starts the same puzzle over. A replayed game is not eligible for high scores.
    void restart();

    [[nodiscard]] SessionState captureState() const;
    void restoreState(const SessionState &state);

Q_SIGNALS:
    /// The whole position changed: a new puzzle or a restart.
    void positionReset();
    /// A tile was placed in or removed from @p cellIndex; also clears its error mark.
    void cellOccupancyChanged(int cellIndex);
    void cellErrorChanged(int cellIndex);
    void poolTileUsedChanged(int tileIndex);

    void stateChanged();
    void elapsedSecondsChanged();
    void penaltySecondsChanged();
    void won(int score);
    void filledWithMistakes();
    void generationFailed();

private:
    void onPuzzleReady(const Puzzle &puzzle);
    /// Puts the state's puzzle on the board, replays its tiles and runs the clock.
    void start(const SessionState &state);
    void setState(State state);
    void clearCounters();
    void checkCompletion();
    void pauseClock();
    /// Marks a wrong tile when error checking is on; returns whether it did.
    bool markIfWrong(int cellIndex);

    PuzzleProvider *const m_provider;
    KrossMathSettings *const m_settings;
    GamePosition m_position;
    KGameClock *const m_clock;
    QElapsedTimer m_sinceTick;
    qint64 m_carriedMs = 0;
    State m_state = State::Idle;
    int m_hints = 0;
    int m_errors = 0;
    bool m_scoreEligible = true;
};

}
