# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later

# Each list is a folder in IDEs.
set(window_files
    mainwindow.h
    mainwindow.cpp
)
set(text_files
    difficultymapping.h
    difficultymapping.cpp
    gametext.h
    gametext.cpp
)
add_library(krossmathdesktop STATIC ${window_files} ${text_files} krossmath.qrc)
source_group("Main window" FILES ${window_files})
source_group("Text and levels" FILES ${text_files})
target_include_directories(krossmathdesktop PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(krossmathdesktop PRIVATE TRANSLATION_DOMAIN="krossmath")
# The board is a static QML module, so its plugin must be linked too.
target_link_libraries(krossmathdesktop
    PUBLIC krossmathcore krossmathboard krossmathboardplugin Qt6::Widgets Qt6::QuickWidgets KF6::XmlGui KDEGames6
    PRIVATE KF6::I18n KF6::I18nQml KF6::ColorScheme KF6::ConfigWidgets KF6::CoreAddons KF6::WidgetsAddons
)

add_executable(krossmath main.cpp)
# For krossmath_version.h.
target_include_directories(krossmath PRIVATE ${PROJECT_BINARY_DIR})
target_link_libraries(krossmath PRIVATE krossmathdesktop KF6::ConfigWidgets KF6::Crash KF6::CoreAddons KF6::DBusAddons KF6::I18n KF6::IconThemes KF6::WindowSystem)

install(TARGETS krossmath ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(PROGRAMS org.kde.krossmath.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.kde.krossmath.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
ecm_install_icons(ICONS icons/sc-apps-krossmath.svg DESTINATION ${KDE_INSTALL_ICONDIR})
