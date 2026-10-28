/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "sessionstate.h"
#include <KSharedConfig>
#include <optional>

namespace KrossMath
{

/// Keeps one saved game in KConfig.
class SessionStore
{
public:
    explicit SessionStore(KSharedConfig::Ptr config);

    void save(const SessionState &state);
    /// A save that cannot be used is removed.
    [[nodiscard]] std::optional<SessionState> load();
    void clear();

private:
    KSharedConfig::Ptr m_config;
};

}
