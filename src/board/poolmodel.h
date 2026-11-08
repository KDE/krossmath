/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "sessionmodel.h"
#include <QQmlEngine>

namespace KrossMath
{

/// The tile pool, read from the session's position.
class PoolModel : public SessionModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by BoardController")
public:
    enum Roles {
        TextRole = Qt::UserRole + 1,
        UsedRole,
        TileKeyRole,
        DescriptionRole,
    };
    explicit PoolModel(QObject *parent = nullptr);

    /// The selected tile is named in its description.
    void setSelectedTile(int tileIndex);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

protected:
    void connectSession(GameSession *session) override;

private:
    [[nodiscard]] QString description(int tileIndex) const;

    int m_selectedTile = -1;
};

}
