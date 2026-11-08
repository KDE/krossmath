/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "cell.h"
#include "gamesession.h"
#include <QQmlEngine>

namespace KrossMath
{

struct GameSessionForeign {
    Q_GADGET
    QML_FOREIGN(KrossMath::GameSession)
    QML_NAMED_ELEMENT(GameSession)
    QML_UNCREATABLE("Set by the main window")
};
}

/// Exposes KrossMath::CellKind to QML as CellKind.
namespace CellKindForeign
{
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(KrossMath)
QML_NAMED_ELEMENT(CellKind)
}
