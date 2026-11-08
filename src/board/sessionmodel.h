/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "gamesession.h"
#include <QAbstractListModel>
#include <QQmlEngine>

namespace KrossMath
{

/// Base for list models that show the session's position.
class SessionModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ANONYMOUS
public:
    using QAbstractListModel::QAbstractListModel;

    virtual void setSession(GameSession *session);

protected:
    [[nodiscard]] GameSession *session() const;
    /// Connections must use this model as context, so setSession() can drop them.
    virtual void connectSession(GameSession *session) = 0;
    void emitRowChanged(int row, const QList<int> &roles);

private:
    GameSession *m_session = nullptr;
};

}
