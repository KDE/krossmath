/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "boardcontroller.h"
#include "puzzle.h"
#include "testpuzzles.h"
#include <QList>
#include <QMetaType>
#include <QString>
#include <Qt>

namespace KrossMathTest
{

/// A plus sign of blanks: [1] + [2] = [3] across, [4] + [2] = [6] down.
/// From the centre each arrow reaches a different blank.
inline KrossMath::Puzzle crossPuzzle()
{
    using namespace KrossMath;
    Puzzle p;
    p.width = 5;
    p.height = 5;
    p.difficulty = Difficulty::Medium;
    p.grid = QList<Cell>(25, Cell(Spacer{}));
    p.grid[2] = NumberCell{.value = 4, .given = false};
    p.grid[7] = OperatorCell{.op = Op::Add, .given = true};
    p.grid[10] = NumberCell{.value = 1, .given = false};
    p.grid[11] = OperatorCell{.op = Op::Add, .given = true};
    p.grid[12] = NumberCell{.value = 2, .given = false};
    p.grid[13] = EqualsCell{};
    p.grid[14] = NumberCell{.value = 3, .given = false};
    p.grid[17] = EqualsCell{};
    p.grid[22] = NumberCell{.value = 6, .given = false};
    p.equations = {Equation{{10, 11, 12, 13, 14}}, Equation{{2, 7, 12, 17, 22}}};
    p.pool = {Tile::fromNumber(1), Tile::fromNumber(2), Tile::fromNumber(3), Tile::fromNumber(4), Tile::fromNumber(6)};
    return p;
}

/// Where a keystroke starts from; none with the keyboard engaged yet.
enum class Start {
    /// Focus on cell 2, both blanks empty, nothing selected, nothing typed.
    Fresh,
    /// As Fresh, with the 3 (tile 0) already placed in cell 2.
    CellFilled,
    /// As Fresh, with the 4 (tile 1) selected.
    FourSelected,
    /// As Fresh, with "1" typed: a prefix of 12, so it is only buffered.
    OneTyped,
    /// As Fresh, with the focus moved down to cell 10.
    OnCellTen,
    /// On crossPuzzle(), with the focus on the centre cell 12.
    CrossCentre,
};

inline KrossMath::Puzzle puzzleFor(Start start)
{
    return start == Start::CrossCentre ? crossPuzzle() : grid();
}

/// Read back before the key is sent, so a row cannot pass from the wrong start.
struct KeyState {
    int currentCell = 2;
    int selectedTile = -1;
    KrossMath::BoardController::FocusArea area = KrossMath::BoardController::FocusArea::Board;
    QString digitBuffer = {};
    QString cell2Text = {};
    QString cell10Text = {};
};

/// Uses only the controller's own entry points, then hands it @p area.
inline void enterStart(KrossMath::BoardController &controller, Start start, KrossMath::BoardController::FocusArea area)
{
    using KrossMath::BoardController;
    switch (start) {
    case Start::Fresh:
        break;
    case Start::CellFilled:
        controller.dropTile(2, 0);
        break;
    case Start::FourSelected:
        controller.selectTile(1);
        break;
    case Start::OneTyped:
        controller.typeDigit(1);
        break;
    case Start::OnCellTen:
    case Start::CrossCentre:
        controller.moveCurrentCell(BoardController::Direction::Down);
        break;
    }
    controller.setFocusArea(area);
}

inline KeyState startingState(Start start, KrossMath::BoardController::FocusArea area)
{
    const bool inPool = area == KrossMath::BoardController::FocusArea::Pool;
    KeyState state{.selectedTile = inPool ? 0 : -1, .area = area};
    switch (start) {
    case Start::Fresh:
        break;
    case Start::CellFilled:
        state.selectedTile = inPool ? 1 : -1;
        state.cell2Text = QStringLiteral("3");
        break;
    case Start::FourSelected:
        state.selectedTile = 1;
        break;
    case Start::OneTyped:
        state.digitBuffer = QStringLiteral("1");
        break;
    case Start::OnCellTen:
        state.currentCell = 10;
        break;
    case Start::CrossCentre:
        state.currentCell = 12;
        break;
    }
    return state;
}

/// Fields left out of a row keep these defaults.
struct KeyRow {
    const char *name = nullptr;
    KrossMath::BoardController::FocusArea area = KrossMath::BoardController::FocusArea::Board;
    Start start = Start::Fresh;
    int key = 0;
    int modifiers = Qt::NoModifier;
    bool consumed = true;
    int currentCell = 2;
    int selectedTile = -1;
    KrossMath::BoardController::FocusArea areaAfter = KrossMath::BoardController::FocusArea::Board;
    QString digitBuffer = {};
    QString cell2Text = {};
    QString cell10Text = {};
};

inline QList<KeyRow> keyRows()
{
    constexpr auto Pool = KrossMath::BoardController::FocusArea::Pool;
    constexpr auto CellFilled = Start::CellFilled;
    constexpr auto FourSelected = Start::FourSelected;
    constexpr auto OneTyped = Start::OneTyped;
    constexpr auto OnCellTen = Start::OnCellTen;
    constexpr auto CrossCentre = Start::CrossCentre;
    return {
        // board: the arrows walk the blanks, stopping where there is none
        {.name = "board left", .key = Qt::Key_Left, .currentCell = 10},
        {.name = "board right", .key = Qt::Key_Right},
        {.name = "board up", .key = Qt::Key_Up},
        {.name = "board down", .key = Qt::Key_Down, .currentCell = 10},
        // board: nothing selected and nothing typed, so a commit changes nothing
        {.name = "board return", .key = Qt::Key_Return},
        {.name = "board enter", .key = Qt::Key_Enter},
        {.name = "board space", .key = Qt::Key_Space},
        {.name = "board escape", .key = Qt::Key_Escape},
        // board: Tab and Backtab hand the keyboard to the pool, which selects the first tile
        {.name = "board tab", .key = Qt::Key_Tab, .selectedTile = 0, .areaAfter = Pool},
        {.name = "board backtab", .key = Qt::Key_Backtab, .selectedTile = 0, .areaAfter = Pool},
        {.name = "board backspace", .key = Qt::Key_Backspace},
        {.name = "board delete", .key = Qt::Key_Delete},
        // board digits: 3 names one tile and places it, 4 names the wrong one and places it,
        // 1 is a prefix of 12 and buffers, every other digit names nothing
        {.name = "board 0", .key = Qt::Key_0},
        {.name = "board 1", .key = Qt::Key_1, .digitBuffer = QStringLiteral("1")},
        {.name = "board 2", .key = Qt::Key_2},
        {.name = "board 3", .key = Qt::Key_3, .cell2Text = QStringLiteral("3")},
        {.name = "board 4", .key = Qt::Key_4, .cell2Text = QStringLiteral("4")},
        {.name = "board 5", .key = Qt::Key_5},
        {.name = "board 6", .key = Qt::Key_6},
        {.name = "board 7", .key = Qt::Key_7},
        {.name = "board 8", .key = Qt::Key_8},
        {.name = "board 9", .key = Qt::Key_9},
        // board negatives: not answered, not consumed, nothing engaged
        {.name = "board a", .key = Qt::Key_A, .consumed = false},
        {.name = "board plus", .key = Qt::Key_Plus, .consumed = false},
        {.name = "board f1", .key = Qt::Key_F1, .consumed = false},
        // board modifiers: Shift is allowed, Ctrl, Alt and Meta leave the key alone
        {.name = "board ctrl+left", .key = Qt::Key_Left, .modifiers = Qt::ControlModifier, .consumed = false},
        {.name = "board shift+tab", .key = Qt::Key_Tab, .modifiers = Qt::ShiftModifier, .selectedTile = 0, .areaAfter = Pool},
        // board, at the centre of the cross: every arrow reaches its own blank
        {.name = "board left, cross centre", .start = CrossCentre, .key = Qt::Key_Left, .currentCell = 10},
        {.name = "board right, cross centre", .start = CrossCentre, .key = Qt::Key_Right, .currentCell = 14},
        {.name = "board up, cross centre", .start = CrossCentre, .key = Qt::Key_Up},
        {.name = "board down, cross centre", .start = CrossCentre, .key = Qt::Key_Down, .currentCell = 22},
        // pool: Left and Right walk the pool, stopping at its ends; Up and Down do nothing
        {.name = "pool left", .area = Pool, .key = Qt::Key_Left, .selectedTile = 0, .areaAfter = Pool},
        {.name = "pool right", .area = Pool, .key = Qt::Key_Right, .selectedTile = 1, .areaAfter = Pool},
        {.name = "pool up", .area = Pool, .key = Qt::Key_Up, .selectedTile = 0, .areaAfter = Pool},
        {.name = "pool down", .area = Pool, .key = Qt::Key_Down, .selectedTile = 0, .areaAfter = Pool},
        // pool: a commit places the selected 3 into cell 2 and hands the keyboard back
        {.name = "pool return", .area = Pool, .key = Qt::Key_Return, .cell2Text = QStringLiteral("3")},
        {.name = "pool enter", .area = Pool, .key = Qt::Key_Enter, .cell2Text = QStringLiteral("3")},
        {.name = "pool space", .area = Pool, .key = Qt::Key_Space, .cell2Text = QStringLiteral("3")},
        // pool: Escape deselects, and deselecting sends the keyboard home
        {.name = "pool escape", .area = Pool, .key = Qt::Key_Escape},
        // pool: Tab and Backtab go back with the tile still selected
        {.name = "pool tab", .area = Pool, .key = Qt::Key_Tab, .selectedTile = 0},
        {.name = "pool backtab", .area = Pool, .key = Qt::Key_Backtab, .selectedTile = 0},
        // pool: a clear or a digit returns the keyboard to the board either way
        {.name = "pool backspace", .area = Pool, .key = Qt::Key_Backspace, .selectedTile = 0},
        {.name = "pool delete", .area = Pool, .key = Qt::Key_Delete, .selectedTile = 0},
        {.name = "pool 0", .area = Pool, .key = Qt::Key_0, .selectedTile = 0},
        {.name = "pool 1", .area = Pool, .key = Qt::Key_1, .selectedTile = 0, .digitBuffer = QStringLiteral("1")},
        {.name = "pool 2", .area = Pool, .key = Qt::Key_2, .selectedTile = 0},
        {.name = "pool 3", .area = Pool, .key = Qt::Key_3, .cell2Text = QStringLiteral("3")},
        {.name = "pool 4", .area = Pool, .key = Qt::Key_4, .cell2Text = QStringLiteral("4")},
        {.name = "pool 5", .area = Pool, .key = Qt::Key_5, .selectedTile = 0},
        {.name = "pool 6", .area = Pool, .key = Qt::Key_6, .selectedTile = 0},
        {.name = "pool 7", .area = Pool, .key = Qt::Key_7, .selectedTile = 0},
        {.name = "pool 8", .area = Pool, .key = Qt::Key_8, .selectedTile = 0},
        {.name = "pool 9", .area = Pool, .key = Qt::Key_9, .selectedTile = 0},
        // pool negatives
        {.name = "pool a", .area = Pool, .key = Qt::Key_A, .consumed = false, .selectedTile = 0, .areaAfter = Pool},
        {.name = "pool plus", .area = Pool, .key = Qt::Key_Plus, .consumed = false, .selectedTile = 0, .areaAfter = Pool},
        {.name = "pool f1", .area = Pool, .key = Qt::Key_F1, .consumed = false, .selectedTile = 0, .areaAfter = Pool},
        // pool modifiers
        {.name = "pool shift+tab", .area = Pool, .key = Qt::Key_Tab, .modifiers = Qt::ShiftModifier, .selectedTile = 0},
        // board, cell 2 already holding the 3: only a clear takes it back
        {.name = "board return, cell filled", .start = CellFilled, .key = Qt::Key_Return, .cell2Text = QStringLiteral("3")},
        {.name = "board escape, cell filled", .start = CellFilled, .key = Qt::Key_Escape, .cell2Text = QStringLiteral("3")},
        {.name = "board backspace, cell filled", .start = CellFilled, .key = Qt::Key_Backspace},
        {.name = "board delete, cell filled", .start = CellFilled, .key = Qt::Key_Delete},
        {.name = "board 4, cell filled", .start = CellFilled, .key = Qt::Key_4, .cell2Text = QStringLiteral("3")},
        // board, the 4 selected: a commit places it, Escape deselects, a clear keeps it
        {.name = "board return, 4 selected", .start = FourSelected, .key = Qt::Key_Return, .cell2Text = QStringLiteral("4")},
        {.name = "board enter, 4 selected", .start = FourSelected, .key = Qt::Key_Enter, .cell2Text = QStringLiteral("4")},
        {.name = "board escape, 4 selected", .start = FourSelected, .key = Qt::Key_Escape},
        {.name = "board backspace, 4 selected", .start = FourSelected, .key = Qt::Key_Backspace, .selectedTile = 1},
        {.name = "board delete, 4 selected", .start = FourSelected, .key = Qt::Key_Delete, .selectedTile = 1},
        {.name = "board tab, 4 selected", .start = FourSelected, .key = Qt::Key_Tab, .selectedTile = 1, .areaAfter = Pool},
        {.name = "board 3, 4 selected", .start = FourSelected, .key = Qt::Key_3, .cell2Text = QStringLiteral("3")},
        {.name = "board left, 4 selected", .start = FourSelected, .key = Qt::Key_Left, .currentCell = 10, .selectedTile = 1},
        // board, "1" typed: a commit places the 1, Escape drops it, a clear trims it,
        // a 2 completes the 12 and a 5 names nothing
        {.name = "board return, 1 typed", .start = OneTyped, .key = Qt::Key_Return, .cell2Text = QStringLiteral("1")},
        {.name = "board escape, 1 typed", .start = OneTyped, .key = Qt::Key_Escape},
        {.name = "board backspace, 1 typed", .start = OneTyped, .key = Qt::Key_Backspace},
        {.name = "board delete, 1 typed", .start = OneTyped, .key = Qt::Key_Delete},
        {.name = "board 1 then 2", .start = OneTyped, .key = Qt::Key_2, .cell2Text = QStringLiteral("12")},
        {.name = "board 1 then 5", .start = OneTyped, .key = Qt::Key_5},
        {.name = "board down, 1 typed", .start = OneTyped, .key = Qt::Key_Down, .currentCell = 10},
        // board, on cell 10: right and up lead back to cell 2, left and down lead nowhere
        {.name = "board left, on cell 10", .start = OnCellTen, .key = Qt::Key_Left, .currentCell = 10},
        {.name = "board right, on cell 10", .start = OnCellTen, .key = Qt::Key_Right},
        {.name = "board up, on cell 10", .start = OnCellTen, .key = Qt::Key_Up},
        {.name = "board down, on cell 10", .start = OnCellTen, .key = Qt::Key_Down, .currentCell = 10},
        {.name = "board 4, on cell 10", .start = OnCellTen, .key = Qt::Key_4, .currentCell = 10, .cell10Text = QStringLiteral("4")},
        // board keypad: the digit is read; Ctrl, Alt and Meta leave it alone
        {.name = "board keypad 3", .key = Qt::Key_3, .modifiers = Qt::KeypadModifier, .cell2Text = QStringLiteral("3")},
        {.name = "board keypad enter, 4 selected",
         .start = FourSelected,
         .key = Qt::Key_Enter,
         .modifiers = Qt::KeypadModifier,
         .cell2Text = QStringLiteral("4")},
        {.name = "board ctrl+3", .key = Qt::Key_3, .modifiers = Qt::ControlModifier, .consumed = false},
        {.name = "board alt+3", .key = Qt::Key_3, .modifiers = Qt::AltModifier, .consumed = false},
        {.name = "board meta+3", .key = Qt::Key_3, .modifiers = Qt::MetaModifier, .consumed = false},
        // pool, the 4 selected: Left and Right step back to the 3 and on to the 1
        {.name = "pool left, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Left, .selectedTile = 0, .areaAfter = Pool},
        {.name = "pool right, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Right, .selectedTile = 2, .areaAfter = Pool},
        {.name = "pool up, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Up, .selectedTile = 1, .areaAfter = Pool},
        {.name = "pool down, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Down, .selectedTile = 1, .areaAfter = Pool},
        {.name = "pool return, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Return, .cell2Text = QStringLiteral("4")},
        {.name = "pool escape, 4 selected", .area = Pool, .start = FourSelected, .key = Qt::Key_Escape},
        // pool, cell 2 already holding the 3 (so the 4 is selected): a clear empties the cell
        {.name = "pool backspace, cell filled", .area = Pool, .start = CellFilled, .key = Qt::Key_Backspace, .selectedTile = 1},
        {.name = "pool delete, cell filled", .area = Pool, .start = CellFilled, .key = Qt::Key_Delete, .selectedTile = 1},
        {.name = "pool tab, cell filled", .area = Pool, .start = CellFilled, .key = Qt::Key_Tab, .selectedTile = 1, .cell2Text = QStringLiteral("3")},
        {.name = "pool backtab, cell filled", .area = Pool, .start = CellFilled, .key = Qt::Key_Backtab, .selectedTile = 1, .cell2Text = QStringLiteral("3")},
        {.name = "pool return, cell filled", .area = Pool, .start = CellFilled, .key = Qt::Key_Return, .selectedTile = 1, .cell2Text = QStringLiteral("3")},
        // pool, "1" typed: a clear trims it, Tab keeps it, a commit places the 1
        {.name = "pool backspace, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Backspace, .selectedTile = 0},
        {.name = "pool delete, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Delete, .selectedTile = 0},
        {.name = "pool tab, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Tab, .selectedTile = 0, .digitBuffer = QStringLiteral("1")},
        {.name = "pool backtab, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Backtab, .selectedTile = 0, .digitBuffer = QStringLiteral("1")},
        {.name = "pool return, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Return, .cell2Text = QStringLiteral("1")},
        {.name = "pool escape, 1 typed", .area = Pool, .start = OneTyped, .key = Qt::Key_Escape},
        {.name = "pool 1 then 2", .area = Pool, .start = OneTyped, .key = Qt::Key_2, .cell2Text = QStringLiteral("12")},
        {.name = "pool 1 then 5", .area = Pool, .start = OneTyped, .key = Qt::Key_5, .selectedTile = 0},
        // pool, on cell 10: the commit lands where the board focus is
        {.name = "pool return, on cell 10", .area = Pool, .start = OnCellTen, .key = Qt::Key_Return, .currentCell = 10, .cell10Text = QStringLiteral("3")},
        // pool keypad and Ctrl
        {.name = "pool keypad enter", .area = Pool, .key = Qt::Key_Enter, .modifiers = Qt::KeypadModifier, .cell2Text = QStringLiteral("3")},
        {.name = "pool keypad 4", .area = Pool, .key = Qt::Key_4, .modifiers = Qt::KeypadModifier, .cell2Text = QStringLiteral("4")},
        {.name = "pool ctrl+4", .area = Pool, .key = Qt::Key_4, .modifiers = Qt::ControlModifier, .consumed = false, .selectedTile = 0, .areaAfter = Pool},
    };
}

}

Q_DECLARE_METATYPE(KrossMathTest::KeyRow)
