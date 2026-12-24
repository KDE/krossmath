# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later

# Each list is a folder in IDEs, in the order the code reads best.
set(model_files
    rules.h
    cell.h
    difficulty.h
    equation.h
    layouts.h
    layouts.cpp
    puzzle.h
    puzzle.cpp
)
set(generator_files
    solver.h
    solver.cpp
    generator.h
    generator.cpp
    puzzleprovider.h
    puzzleprovider.cpp
    generatorprovider.h
    generatorprovider.cpp
)
set(game_files
    scoring.h
    gameposition.h
    gameposition.cpp
    gamesession.h
    gamesession.cpp
)
set(saved_game_files
    sessionstate.h
    sessionstore.h
    sessionstore.cpp
)
add_library(krossmathcore STATIC ${model_files} ${generator_files} ${game_files} ${saved_game_files})
source_group("Model" FILES ${model_files})
source_group("Generator" FILES ${generator_files})
source_group("Game" FILES ${game_files})
source_group("Saved game" FILES ${saved_game_files})

ecm_qt_declare_logging_category(krossmathcore
    HEADER krossmath_debug.h
    IDENTIFIER KROSSMATH_LOG
    CATEGORY_NAME org.kde.krossmath
    DESCRIPTION "KrossMath"
    EXPORT KROSSMATH
)
kconfig_add_kcfg_files(krossmathcore GENERATE_MOC krossmathsettings.kcfgc)
install(FILES krossmathsettings.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR})
target_include_directories(krossmathcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(krossmathcore
    PUBLIC Qt6::Core KF6::ConfigCore
    PRIVATE Qt6::Concurrent KDEGames6
)

# For the board module's QML_FOREIGN declarations.
qt6_extract_metatypes(krossmathcore)
