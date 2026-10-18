/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "generatorprovider.h"

#include "generator.h"
#include <QRandomGenerator>
#include <QtConcurrentRun>

namespace KrossMath
{

GeneratorProvider::GeneratorProvider(QObject *parent)
    : PuzzleProvider(parent)
{
    connect(&m_watcher, &QFutureWatcherBase::finished, this, [this] {
        // result() would block on an unfinished future.
        if (!m_watcher.isFinished() || m_watcher.isCanceled()) {
            return;
        }
        const std::optional<Puzzle> result = m_watcher.result();
        if (result.has_value()) {
            Q_EMIT puzzleReady(*result);
        } else {
            Q_EMIT generationFailed();
        }
    });
}

GeneratorProvider::~GeneratorProvider()
{
    cancel();
    m_watcher.waitForFinished();
}

void GeneratorProvider::requestPuzzle(Difficulty difficulty)
{
    // The old worker stops on its own and finishes unobserved.
    cancel();
    const quint32 seed = QRandomGenerator::global()->generate();
    m_watcher.setFuture(QtConcurrent::run([difficulty, seed](QPromise<std::optional<Puzzle>> &promise) {
        promise.addResult(generate(difficulty, seed, [&promise] {
            return promise.isCanceled();
        }));
    }));
}

void GeneratorProvider::cancel()
{
    m_watcher.future().cancel();
}

}

#include "moc_generatorprovider.cpp"
