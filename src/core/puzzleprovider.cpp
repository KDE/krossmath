/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "puzzleprovider.h"

namespace KrossMath
{

PuzzleProvider::PuzzleProvider(QObject *parent)
    : QObject(parent)
{
}

PuzzleProvider::~PuzzleProvider() = default;

}

#include "moc_puzzleprovider.cpp"
