/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzleprovider.h"

namespace KrossMathTest
{

class CannedPuzzleProvider : public KrossMath::PuzzleProvider
{
public:
    explicit CannedPuzzleProvider(KrossMath::Puzzle puzzle, QObject *parent = nullptr)
        : PuzzleProvider(parent)
        , m_puzzle(std::move(puzzle))
    {
    }
    void requestPuzzle(KrossMath::Difficulty) override
    {
        if (m_hold) {
            // A later request replaces a held one, as with a real provider.
            m_pending = true;
            return;
        }
        const bool fail = m_failNextRequest;
        m_failNextRequest = false;
        answer(fail);
    }
    void cancel() override
    {
    }
    /// Only the next request fails. Immediate mode only.
    void setFailNextRequest(bool fail)
    {
        m_failNextRequest = fail;
    }
    /// Holds requests until release() or releaseFailure(), so Generating can be observed.
    void setHold(bool hold)
    {
        m_hold = hold;
    }
    /// False when nothing is pending.
    bool release()
    {
        return answerPending(false);
    }
    /// False when nothing is pending.
    bool releaseFailure()
    {
        return answerPending(true);
    }

private:
    void answer(bool fail)
    {
        if (fail) {
            Q_EMIT generationFailed();
        } else {
            Q_EMIT puzzleReady(m_puzzle);
        }
    }
    bool answerPending(bool fail)
    {
        if (!m_pending) {
            return false;
        }
        m_pending = false;
        answer(fail);
        return true;
    }

    KrossMath::Puzzle m_puzzle;
    bool m_failNextRequest = false;
    bool m_hold = false;
    bool m_pending = false;
};

}
