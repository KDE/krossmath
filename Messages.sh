#! /usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
# SPDX-License-Identifier: GPL-2.0-or-later
$EXTRACTRC `find . -name \*.rc -o -name \*.kcfg` >> rc.cpp
$XGETTEXT `find src -name \*.cpp -o -name \*.h -o -name \*.qml` rc.cpp -o $podir/krossmath.pot
rm -f rc.cpp
