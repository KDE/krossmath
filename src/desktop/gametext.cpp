/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "gametext.h"

#include <KFormat>
#include <KLocalizedString>
#include <QStringList>
#include <algorithm>

namespace KrossMath
{

QString formatDuration(int seconds)
{
    const quint64 milliseconds = static_cast<quint64>(std::max(0, seconds)) * 1000;
    const KFormat format;
    return format.formatDuration(milliseconds, seconds < 3600 ? KFormat::FoldHours : KFormat::DefaultDuration);
}

QString penaltyText(int penaltySeconds)
{
    if (penaltySeconds <= 0) {
        return {};
    }
    return i18ncp("@info:status penalty added to the score", "+%1 second", "+%1 seconds", penaltySeconds);
}

QString resultText(int elapsedSeconds, int hints, int errors, int score, bool scoreEligible, int tablePosition)
{
    QStringList lines;
    // i18n: the summary lines are shown together, one per line
    lines += i18nc("@info end-of-game summary", "Solved in %1.", formatDuration(elapsedSeconds));
    if (hints > 0) {
        lines += i18ncp("@info end-of-game summary", "%1 hint used.", "%1 hints used.", hints);
    }
    if (errors > 0) {
        lines += i18ncp("@info end-of-game summary", "%1 mistake made.", "%1 mistakes made.", errors);
    }
    // i18n: %1 is the play time plus penalty seconds
    lines += i18nc("@info end-of-game summary", "Final score: %1.", formatDuration(score));
    if (!scoreEligible) {
        lines += i18nc("@info end-of-game summary", "This game does not enter the high score table.");
    } else if (tablePosition > 0) {
        // i18n: %1 is the place in the table, 1 being the best
        lines += i18nc("@info end-of-game summary", "That is number %1 in the high score table.", tablePosition);
    }
    return lines.join(QLatin1Char('\n'));
}

}
