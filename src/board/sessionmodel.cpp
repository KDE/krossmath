/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionmodel.h"

namespace KrossMath
{

void SessionModel::setSession(GameSession *session)
{
    if (m_session == session) {
        return;
    }
    if (m_session) {
        disconnect(m_session, nullptr, this, nullptr);
    }

    beginResetModel();
    m_session = session;
    endResetModel();

    if (m_session) {
        connect(m_session, &GameSession::positionReset, this, [this] {
            beginResetModel();
            endResetModel();
        });
        connectSession(m_session);
    }
}

GameSession *SessionModel::session() const
{
    return m_session;
}

void SessionModel::emitRowChanged(int row, const QList<int> &roles)
{
    if (row < 0 || row >= rowCount()) {
        return;
    }
    const QModelIndex idx = index(row, 0);
    Q_EMIT dataChanged(idx, idx, roles);
}
}

#include "moc_sessionmodel.cpp"
