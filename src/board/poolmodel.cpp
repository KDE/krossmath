/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "poolmodel.h"

#include "spokentext.h"
#include <optional>

namespace KrossMath
{

PoolModel::PoolModel(QObject *parent)
    : SessionModel(parent)
{
}

void PoolModel::connectSession(GameSession *session)
{
    connect(session, &GameSession::poolTileUsedChanged, this, [this](int tileIndex) {
        emitRowChanged(tileIndex, {UsedRole, DescriptionRole});
    });
}

void PoolModel::setSelectedTile(int tileIndex)
{
    if (m_selectedTile == tileIndex) {
        return;
    }
    const int previous = m_selectedTile;
    m_selectedTile = tileIndex;
    emitRowChanged(previous, {DescriptionRole});
    emitRowChanged(tileIndex, {DescriptionRole});
}

QString PoolModel::description(int tileIndex) const
{
    const GamePosition &position = session()->position();
    const QString text = spokenText(*position.tileAt(tileIndex));
    // The place tells equal tiles apart.
    const int place = tileIndex + 1;
    const int count = position.poolSize();
    if (position.isUsed(tileIndex)) {
        // i18n: %1 is a number or the spoken name of an operator, %2 the tile's place in the pool, %3 the number of tiles
        return i18nc("@info accessible name of a used pool tile", "Tile %1, used, %2 of %3", text, place, count);
    }
    if (tileIndex == m_selectedTile) {
        // i18n: %1 is a number or the spoken name of an operator, %2 the tile's place in the pool, %3 the number of tiles
        return i18nc("@info accessible name of the selected pool tile", "Tile %1, selected, %2 of %3", text, place, count);
    }
    // i18n: %1 is a number or the spoken name of an operator, %2 the tile's place in the pool, %3 the number of tiles
    return i18nc("@info accessible name of a pool tile", "Tile %1, %2 of %3", text, place, count);
}

int PoolModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid() || !session()) {
        return 0;
    }
    return session()->position().poolSize();
}

QVariant PoolModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || !session()) {
        return {};
    }
    const GamePosition &position = session()->position();
    const std::optional<Tile> tile = position.tileAt(index.row());
    if (!tile) {
        return {};
    }
    switch (role) {
    case TextRole:
        return tile->text();
    case UsedRole:
        return position.isUsed(index.row());
    case TileKeyRole:
        return kindKey(tile->kind);
    case DescriptionRole:
        return description(index.row());
    default:
        break;
    }
    return {};
}

QHash<int, QByteArray> PoolModel::roleNames() const
{
    return {{TextRole, "text"}, {UsedRole, "used"}, {TileKeyRole, "tileKey"}, {DescriptionRole, "description"}};
}

}

#include "moc_poolmodel.cpp"
