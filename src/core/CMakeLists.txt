# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later

add_library(krossmathcore STATIC
    rules.h
    cell.h
    difficulty.h
    equation.h
    layouts.h
    layouts.cpp
    puzzle.h
    puzzle.cpp
    solver.h
    solver.cpp
    generator.h
    generator.cpp
    scoring.h
    gameposition.h
    gameposition.cpp
    puzzleprovider.h
    puzzleprovider.cpp
    generatorprovider.h
    generatorprovider.cpp
)
ecm_qt_declare_logging_category(krossmathcore
    HEADER krossmath_debug.h
    IDENTIFIER KROSSMATH_LOG
    CATEGORY_NAME org.kde.krossmath
    DESCRIPTION "KrossMath"
    EXPORT KROSSMATH
)
target_include_directories(krossmathcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(krossmathcore
    PUBLIC Qt6::Core
    PRIVATE Qt6::Concurrent
)
