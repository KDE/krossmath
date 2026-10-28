/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gamesession.h"

#include "krossmathsettings.h"
#include "scoring.h"
#include <KGameClock>
#include <algorithm>

namespace KrossMath
{

GameSession::GameSession(PuzzleProvider *provider, KrossMathSettings *settings, QObject *parent)
    : QObject(parent)
    , m_provider(provider)
    , m_settings(settings)
    , m_clock(new KGameClock(this))
{
    connect(m_clock, &KGameClock::timeChanged, this, [this] {
        m_sinceTick.start();
        Q_EMIT elapsedSecondsChanged();
    });
    connect(m_provider, &PuzzleProvider::puzzleReady, this, &GameSession::onPuzzleReady);
    connect(m_provider, &PuzzleProvider::generationFailed, this, [this] {
        m_clock->pause();
        clearCounters();
        m_position.setPuzzle(Puzzle{});
        Q_EMIT positionReset();
        setState(State::Idle);
        Q_EMIT penaltySecondsChanged();
        Q_EMIT generationFailed();
    });
    connect(m_settings, &KrossMathSettings::errorCheckChanged, this, [this] {
        if (!inProgress()) {
            return;
        }
        const auto blanks = m_position.blankCells();
        for (int cellIndex : blanks) {
            if (m_position.isEmpty(cellIndex)) {
                continue;
            }
            if (m_settings->errorCheck()) {
                // Seeing which placed tiles are right is free, but the game no longer scores.
                m_scoreEligible = false;
            }
            if (markIfWrong(cellIndex) || m_position.setError(cellIndex, false)) {
                Q_EMIT cellErrorChanged(cellIndex);
            }
        }
    });
}

GameSession::State GameSession::state() const
{
    return m_state;
}

int GameSession::elapsedSeconds() const
{
    return Scoring::saturated(m_clock->seconds());
}

int GameSession::penaltySeconds() const
{
    return Scoring::penalty(m_hints, m_errors);
}

int GameSession::hintsUsed() const
{
    return m_hints;
}

int GameSession::errorsMade() const
{
    return m_errors;
}

bool GameSession::scoreEligible() const
{
    return m_scoreEligible;
}

const GamePosition &GameSession::position() const
{
    return m_position;
}

bool GameSession::inProgress() const
{
    return m_state == State::Running || m_state == State::Paused;
}

bool GameSession::canRestart() const
{
    return inProgress() || m_state == State::Won;
}

void GameSession::newGame(Difficulty difficulty)
{
    m_provider->cancel();
    m_clock->pause();
    clearCounters();
    m_scoreEligible = true;
    setState(State::Generating);
    Q_EMIT penaltySecondsChanged();
    m_provider->requestPuzzle(difficulty);
}

bool GameSession::place(int cellIndex, int tileIndex)
{
    if (m_state != State::Running || !m_position.place(cellIndex, tileIndex)) {
        return false;
    }
    Q_EMIT cellOccupancyChanged(cellIndex);
    Q_EMIT poolTileUsedChanged(tileIndex);
    if (markIfWrong(cellIndex)) {
        ++m_errors;
        Q_EMIT cellErrorChanged(cellIndex);
        Q_EMIT penaltySecondsChanged();
    }
    checkCompletion();
    return true;
}

bool GameSession::clearCell(int cellIndex)
{
    if (m_state != State::Running) {
        return false;
    }
    const auto removed = m_position.clearCell(cellIndex);
    if (!removed) {
        return false;
    }
    Q_EMIT cellOccupancyChanged(cellIndex);
    Q_EMIT poolTileUsedChanged(removed->tileIndex);
    return true;
}

bool GameSession::hint(int cellIndex)
{
    if (m_state != State::Running) {
        return false;
    }
    const auto blanks = m_position.blankCells();
    const auto notRight = [this](int cell) {
        return !m_position.matchesSolution(cell);
    };
    if (!m_position.isBlank(cellIndex) || !notRight(cellIndex)) {
        // Help with the first cell that needs it instead.
        const auto next = std::ranges::find_if(blanks, notRight);
        Q_ASSERT(next != blanks.cend());
        cellIndex = *next;
    }
    const Tile solution = *m_position.solutionTile(cellIndex);
    if (m_position.findFree(solution) < 0) {
        // Every matching tile is in a wrong cell, so take one back.
        const auto holder = std::ranges::find_if(blanks, [&](int cell) {
            const auto placed = m_position.placedAt(cell);
            return placed && placed->tile == solution && notRight(cell);
        });
        Q_ASSERT(holder != blanks.cend());
        clearCell(*holder);
    }
    if (m_position.placedAt(cellIndex)) {
        clearCell(cellIndex);
    }
    const int tileIndex = m_position.findFree(solution);
    const bool placed = m_position.place(cellIndex, tileIndex);
    Q_ASSERT(placed);
    Q_UNUSED(placed)
    Q_EMIT cellOccupancyChanged(cellIndex);
    Q_EMIT poolTileUsedChanged(tileIndex);
    ++m_hints;
    Q_EMIT penaltySecondsChanged();
    checkCompletion();
    return true;
}

void GameSession::togglePause()
{
    if (m_state == State::Running) {
        pauseClock();
        setState(State::Paused);
    } else if (m_state == State::Paused) {
        m_sinceTick.start();
        m_clock->resume();
        setState(State::Running);
    }
}

void GameSession::restart()
{
    if (!canRestart()) {
        return;
    }
    // Before the reset, so listeners do not see the old state.
    clearCounters();
    m_scoreEligible = false;
    m_clock->resume();
    setState(State::Running);
    m_position.reset();
    Q_EMIT positionReset();
    Q_EMIT penaltySecondsChanged();
}

SessionState GameSession::captureState() const
{
    SessionState state;
    state.puzzle = m_position.puzzle();
    state.elapsedSeconds = Scoring::saturated(m_clock->seconds() + (m_state == State::Running ? (m_carriedMs + m_sinceTick.elapsed()) / 1000 : 0));
    state.hints = m_hints;
    state.errors = m_errors;
    state.scoreEligible = m_scoreEligible;
    state.errorCheck = m_settings->errorCheck();
    const auto blanks = m_position.blankCells();
    for (int cellIndex : blanks) {
        if (const auto placed = m_position.placedAt(cellIndex)) {
            state.placements.append({.cellIndex = cellIndex, .tileIndex = placed->tileIndex});
        }
    }
    return state;
}

void GameSession::restoreState(const SessionState &state)
{
    m_provider->cancel();
    start(state);
}

void GameSession::onPuzzleReady(const Puzzle &puzzle)
{
    // A new game is a save with nothing played.
    SessionState state;
    state.puzzle = puzzle;
    start(state);
}

void GameSession::start(const SessionState &state)
{
    m_position.setPuzzle(state.puzzle);
    clearCounters();
    m_clock->setTime(state.elapsedSeconds);
    m_hints = state.hints;
    m_errors = state.errors;
    m_scoreEligible = state.scoreEligible;
    for (const auto &placement : state.placements) {
        if (m_position.place(placement.cellIndex, placement.tileIndex)) {
            markIfWrong(placement.cellIndex);
            // Turned on since the save: as when it is turned on during the game.
            m_scoreEligible = m_scoreEligible && (state.errorCheck || !m_settings->errorCheck());
        }
    }
    Q_EMIT positionReset();
    m_clock->resume();
    Q_EMIT penaltySecondsChanged();
    setState(State::Running);
    checkCompletion();
}

void GameSession::setState(State state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    Q_EMIT stateChanged();
}

void GameSession::clearCounters()
{
    m_hints = 0;
    m_errors = 0;
    m_carriedMs = 0;
    m_clock->setTime(0);
}

void GameSession::checkCompletion()
{
    if (!m_position.isComplete()) {
        return;
    }
    if (!m_position.isSolved()) {
        Q_EMIT filledWithMistakes();
        return;
    }
    pauseClock();
    setState(State::Won);
    Q_EMIT won(Scoring::score(elapsedSeconds(), m_hints, m_errors));
}

void GameSession::pauseClock()
{
    m_clock->pause();
    // KGameClock drops the part of a second that had run, so keep it for later.
    m_carriedMs += m_sinceTick.elapsed();
    if (m_carriedMs >= 1000) {
        m_carriedMs -= 1000;
        m_clock->setTime(m_clock->seconds() + 1);
    }
}

bool GameSession::markIfWrong(int cellIndex)
{
    if (!m_settings->errorCheck() || m_position.matchesSolution(cellIndex)) {
        return false;
    }
    m_position.setError(cellIndex, true);
    return true;
}
}

#include "moc_gamesession.cpp"
