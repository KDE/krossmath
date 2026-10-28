# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later

include(ECMAddTests)

ecm_add_tests(
    rulestest.cpp
    valuetypestest.cpp
    layoutstest.cpp
    solvertest.cpp
    generatortest.cpp
    scoringtest.cpp
    positiontest.cpp
    providertest.cpp
    gamesessiontest.cpp
    sessionstoretest.cpp
    LINK_LIBRARIES krossmathcore Qt6::Test KDEGames6
)
