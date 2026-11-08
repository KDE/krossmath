/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "sessionmodel.h"
#include <QQmlEngine>

namespace KrossMath
{

/// The board's cells, read from the session's position.
class BoardModel : public SessionModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by BoardController")
    Q_PROPERTY(int gridColumns READ gridColumns NOTIFY boardReset)
    Q_PROPERTY(int gridRows READ gridRows NOTIFY boardReset)
public:
    enum Roles {
        KindRole = Qt::UserRole + 1,
        TextRole,
        GivenRole,
        FilledRole,
        ErrorRole,
        /// Accessible name; empty for cells outside the puzzle.
        DescriptionRole,
        /// The drag key a blank accepts.
        CellKeyRole,
    };
    explicit BoardModel(QObject *parent = nullptr);

    void setSession(GameSession *session) override;

    /// rowCount() is the number of all cells.
    [[nodiscard]] int gridColumns() const;
    [[nodiscard]] int gridRows() const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void boardReset();

protected:
    void connectSession(GameSession *session) override;

private:
    [[nodiscard]] QString description(int cellIndex) const;
};

}
