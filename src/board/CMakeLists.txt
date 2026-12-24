# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later

# Each list is a folder in IDEs.
set(model_files
    coretypes.h
    sessionmodel.h
    sessionmodel.cpp
    boardmodel.h
    boardmodel.cpp
    poolmodel.h
    poolmodel.cpp
    spokentext.h
)
set(controller_files
    boardcontroller.h
    boardcontroller.cpp
)
set(theme_files
    boardtheme.h
)
qt_add_library(krossmathboard STATIC)

qt_add_qml_module(krossmathboard
    URI org.kde.krossmath.board
    VERSION 1.0
    CLASS_NAME KrossMathBoardPlugin
    RESOURCE_PREFIX "/qt/qml"
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/kde/krossmath/board
    OUTPUT_TARGETS boardHelperTargets
    QML_FILES
        BoardScreen.qml
        BoardView.qml
        CellDelegate.qml
        FittedLabel.qml
        TilePool.qml
        TileDelegate.qml
        TileFace.qml
    SOURCES ${model_files} ${controller_files} ${theme_files}
)
# Qt keeps the QML files in "Source Files" itself.
source_group("Models" FILES ${model_files})
source_group("Controller" FILES ${controller_files})
source_group("Theme" FILES ${theme_files})

# Qt gives its helper targets the AUTOMOC include paths of the module and the plugin,
# but does not make them wait for AUTOMOC (-Wmissing-include-dirs).
foreach(helper IN LISTS boardHelperTargets)
    add_dependencies(${helper} krossmathboard_autogen krossmathboardplugin_autogen)
endforeach()

target_include_directories(krossmathboard PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(krossmathboard PRIVATE TRANSLATION_DOMAIN="krossmath")
target_link_libraries(krossmathboard
    PUBLIC krossmathcore Qt6::Quick
    PRIVATE KF6::I18n
)
