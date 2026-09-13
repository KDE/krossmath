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
)
target_include_directories(krossmathcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(krossmathcore
    PUBLIC Qt6::Core
)
