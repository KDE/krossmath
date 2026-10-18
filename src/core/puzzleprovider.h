/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzle.h"
#include <QObject>

namespace KrossMath
{

/// Emits puzzleReady or generationFailed once per request; cancel() drops the request silently.
class PuzzleProvider : public QObject
{
    Q_OBJECT
public:
    explicit PuzzleProvider(QObject *parent = nullptr);
    ~PuzzleProvider() override;

    virtual void requestPuzzle(Difficulty difficulty) = 0;
    virtual void cancel() = 0;

Q_SIGNALS:
    void puzzleReady(const KrossMath::Puzzle &puzzle);
    void generationFailed();
};

}
