/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardmodel.h"

#include "spokentext.h"
#include <optional>

namespace KrossMath
{

// A missing KindRole reads as 0, which must mean Spacer.
static_assert(static_cast<int>(CellKind::Spacer) == 0);

BoardModel::BoardModel(QObject *parent)
    : SessionModel(parent)
{
}

void BoardModel::connectSession(GameSession *session)
{
    connect(session, &GameSession::positionReset, this, &BoardModel::boardReset);
    connect(session, &GameSession::cellOccupancyChanged, this, [this](int cellIndex) {
        emitRowChanged(cellIndex, {TextRole, FilledRole, ErrorRole, DescriptionRole});
    });
    connect(session, &GameSession::cellErrorChanged, this, [this](int cellIndex) {
        emitRowChanged(cellIndex, {ErrorRole, DescriptionRole});
    });
}

void BoardModel::setSession(GameSession *session)
{
    if (this->session() == session) {
        return;
    }
    SessionModel::setSession(session);
    Q_EMIT boardReset();
}

int BoardModel::gridColumns() const
{
    return session() ? session()->position().columns() : 0;
}

int BoardModel::gridRows() const
{
    return session() ? session()->position().rows() : 0;
}

QString BoardModel::description(int cellIndex) const
{
    const GamePosition &position = session()->position();
    const int columns = position.columns();
    if (columns <= 0) {
        return {};
    }
    if (position.cellKind(cellIndex) == KrossMath::CellKind::Spacer) {
        return {};
    }
    const int row = cellIndex / columns + 1;
    const int column = cellIndex % columns + 1;
    const std::optional<Tile> shown = position.shownTile(cellIndex);
    const QString text = shown ? spokenText(*shown) : position.cellText(cellIndex);
    if (!position.isBlank(cellIndex)) {
        // i18n: %1 is a number or the spoken name of an operator
        return i18nc("@info accessible name of a given cell", "%1, row %2, column %3", text, row, column);
    }
    if (text.isEmpty()) {
        return i18nc("@info accessible name of an empty cell", "Empty cell, row %1, column %2", row, column);
    }
    if (position.hasError(cellIndex)) {
        // i18n: %1 is a number or the spoken name of an operator
        return i18nc("@info accessible name of a cell with a wrong tile", "%1, wrong, row %2, column %3", text, row, column);
    }
    // i18n: %1 is a number or the spoken name of an operator
    return i18nc("@info accessible name of a filled cell", "%1, placed, row %2, column %3", text, row, column);
}

int BoardModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid() || !session()) {
        return 0;
    }
    return session()->position().cellCount();
}

QVariant BoardModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || !session()) {
        return {};
    }
    const GamePosition &position = session()->position();
    const int i = index.row();
    if (i >= position.cellCount()) {
        return {};
    }
    switch (role) {
    case KindRole:
        return static_cast<int>(position.cellKind(i));
    case TextRole:
        return position.cellText(i);
    case GivenRole:
        return !position.isBlank(i);
    case FilledRole:
        return position.placedAt(i).has_value();
    case ErrorRole:
        return position.hasError(i);
    case DescriptionRole:
        return description(i);
    case CellKeyRole: {
        // Empty unless the cell is a blank.
        const std::optional<Tile> solution = position.solutionTile(i);
        return solution ? kindKey(solution->kind) : QString();
    }
    default:
        break;
    }
    return {};
}

QHash<int, QByteArray> BoardModel::roleNames() const
{
    return {{KindRole, "kind"},
            {TextRole, "text"},
            {GivenRole, "given"},
            {FilledRole, "filled"},
            {ErrorRole, "error"},
            {DescriptionRole, "description"},
            {CellKeyRole, "cellKey"}};
}
}

#include "moc_boardmodel.cpp"
