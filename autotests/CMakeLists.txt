# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: BSD-2-Clause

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

# The tests check English strings.
ecm_add_tests(
    boardthemetest.cpp
    boardcontrollertest.cpp
    modelstest.cpp
    ENVIRONMENT QT_QPA_PLATFORM=offscreen LANGUAGE=en_US
    LINK_LIBRARIES krossmathboard Qt6::Test
)

set(qmlloadtest_env QT_QPA_PLATFORM=offscreen LANGUAGE=en_US)
if(WIN32)
    # Offscreen looks for fonts only next to Qt, and the test needs real ones.
    file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" windows_fonts)
    list(APPEND qmlloadtest_env QT_QPA_FONTDIR=${windows_fonts})
endif()

# KF6::I18nQml gives the test's own engines the i18n context.
ecm_add_test(qmlloadtest.cpp
    COMPILE_DEFINITIONS TRANSLATION_DOMAIN="krossmath"
    ENVIRONMENT ${qmlloadtest_env}
    LINK_LIBRARIES krossmathboard krossmathboardplugin Qt6::Test KF6::I18nQml
)

ecm_add_tests(
    mainwindowtest.cpp
    difficultymappingtest.cpp
    gametexttest.cpp
    ENVIRONMENT QT_QPA_PLATFORM=offscreen LANGUAGE=en_US
    LINK_LIBRARIES krossmathdesktop Qt6::Test KF6::I18n
)
