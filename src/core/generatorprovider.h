/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "puzzleprovider.h"
#include <QFutureWatcher>

namespace KrossMath
{

/// Generates puzzles in a worker thread.
class GeneratorProvider final : public PuzzleProvider
{
    Q_OBJECT
public:
    explicit GeneratorProvider(QObject *parent = nullptr);
    ~GeneratorProvider() override;

    void requestPuzzle(Difficulty difficulty) override;
    void cancel() override;

private:
    QFutureWatcher<std::optional<Puzzle>> m_watcher;
};

}
