/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardfixture.h"
#include "keyrows.h"
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <array>

using namespace KrossMath;
using namespace KrossMathTest;

class BoardControllerTest : public QObject
{
    Q_OBJECT

    using Fixture = BoardFixture;

private Q_SLOTS:
    // Each name must also not contain the sign itself.
    void operatorsAreSpokenAsWordsNotSigns()
    {
        // Every operator as a given and as a tile; x and / go in spacer cells 11 and 16.
        Puzzle everyOperator = grid();
        everyOperator.grid[11] = OperatorCell{.op = Op::Mul, .given = true};
        everyOperator.grid[16] = OperatorCell{.op = Op::Div, .given = true};
        for (const Op op : {Op::Add, Op::Sub, Op::Mul, Op::Div}) {
            everyOperator.pool.append(Tile::fromOp(op));
        }
        Fixture f(everyOperator);
        struct Wanted {
            int cell;
            Op op;
            const char *word;
        };
        const std::array<Wanted, 4> wanted{{{.cell = 1, .op = Op::Add, .word = "plus"},
                                            {.cell = 5, .op = Op::Sub, .word = "minus"},
                                            {.cell = 11, .op = Op::Mul, .word = "times"},
                                            {.cell = 16, .op = Op::Div, .word = "divided by"}}};

        for (const auto &want : wanted) {
            const QString said = cellDescription(f.controller, want.cell);
            QVERIFY2(said.contains(QString::fromLatin1(want.word)), qPrintable(said));
            QVERIFY2(!said.contains(QString(opChar(want.op))), qPrintable(said));
        }

        // The operator tiles come after grid()'s own.
        const int firstOperatorTile = static_cast<int>(grid().pool.size());
        for (int i = 0; i < 4; ++i) {
            const QString said = tileDescription(f.controller, firstOperatorTile + i);
            QVERIFY2(said.contains(QString::fromLatin1(wanted[i].word)), qPrintable(said));
            QVERIFY2(!said.contains(QString(opChar(wanted[i].op))), qPrintable(said));
        }
    }
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }
    void newBoardFocusesTheFirstBlank()
    {
        Fixture f(decoyRow());
        QCOMPARE(f.controller.currentCell(), 2);
        QCOMPARE(f.controller.selectedTile(), -1);
        Fixture g(twoBlankRow());
        QCOMPARE(g.controller.currentCell(), 0); // the first blank
    }
    void selectingATileNotifiesAndToggles()
    {
        Fixture f(decoyRow());
        QSignalSpy spy(&f.controller, &BoardController::selectedTileChanged);
        f.controller.selectTile(0);
        QCOMPARE(f.controller.selectedTile(), 0);
        QCOMPARE(spy.count(), 1);
        f.controller.selectTile(0); // same tile again deselects
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(spy.count(), 2);
        f.controller.cancelEntry(); // nothing is selected, so no signal
        QCOMPARE(spy.count(), 2);
    }
    void usedTilesCannotBeSelected()
    {
        Fixture f(decoyRow());
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.controller.selectedTile(), -1); // consumed by the placement
        f.controller.selectTile(0); // tile 0 is now used
        QCOMPARE(f.controller.selectedTile(), -1);
    }
    void activatingWithASelectionPlacesAndMovesFocus()
    {
        Fixture f(twoBlankRow()); // focus starts on blank 0
        QSignalSpy focusSpy(&f.controller, &BoardController::currentCellChanged);
        f.controller.selectTile(1); // the 4 that cell 2 wants
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.session.position().placedAt(2)->tileIndex, 1);
        QCOMPARE(f.controller.currentCell(), 2); // the placement took the focus with it
        QCOMPARE(focusSpy.count(), 1);
        QCOMPARE(f.session.state(), GameSession::State::Running); // cell 0 is still open
        f.controller.selectTile(0); // and the 3 that cell 0 wants
        QVERIFY(f.controller.activateCell(0));
        QCOMPARE(f.session.state(), GameSession::State::Won);
    }
    void activatingAnEmptyCellWithNoSelectionOnlyMovesFocus()
    {
        Fixture f(twoBlankRow());
        QCOMPARE(f.controller.currentCell(), 0);
        QVERIFY(!f.controller.activateCell(2)); // nothing selected, cell 2 is an empty blank
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void activatingAFilledCellWithNoSelectionClearsIt()
    {
        Fixture f(twoBlankRow());
        f.controller.selectTile(2); // the decoy 5 — wrong, so the board is not solved
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.session.position().placedAt(2)->tileIndex, 2);
        f.controller.moveCurrentCell(BoardController::Direction::Left); // step off the cell about to be cleared
        QCOMPARE(f.controller.currentCell(), 0);
        QVERIFY(f.controller.activateCell(2)); // no selection now → clears
        QVERIFY(!f.session.position().placedAt(2).has_value());
        QVERIFY(!f.session.position().isUsed(2));
        QCOMPARE(f.controller.currentCell(), 2); // and clearing takes the focus too
    }
    void activatingANonBlankCellDoesNothing()
    {
        Fixture f(decoyRow());
        f.controller.selectTile(0);
        QVERIFY(!f.controller.activateCell(0)); // a given number
        QVERIFY(!f.controller.activateCell(3)); // the equals sign
        QCOMPARE(f.controller.selectedTile(), 0); // selection survives a no-op
        QCOMPARE(f.controller.currentCell(), 2); // and so does the focus
        // With nothing selected, the controller itself must refuse these cells.
        f.controller.cancelEntry();
        QCOMPARE(f.controller.selectedTile(), -1);
        QVERIFY(!f.controller.activateCell(0));
        QVERIFY(!f.controller.activateCell(3));
        QVERIFY(!f.controller.activateCell(99)); // and off the grid entirely
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void swappingTheSessionDetachesFromTheOldBoard()
    {
        Fixture f(decoyRow());
        CannedPuzzleProvider otherProvider(decoyRow());
        GameSession other(&otherProvider, &f.settings);
        f.controller.setSession(&other);
        other.newGame(Difficulty::Easy);
        f.controller.selectTile(0);
        f.session.newGame(Difficulty::Easy); // only the abandoned board resets
        QCOMPARE(f.controller.selectedTile(), 0);
        f.controller.setSession(nullptr); // detaching leaves nothing selected
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.currentCell(), -1);
    }
    void activationIsIgnoredWhilePaused()
    {
        Fixture f(twoBlankRow());
        f.controller.selectTile(1);
        f.session.togglePause();
        QVERIFY(!f.controller.activateCell(2));
        QVERIFY(!f.session.position().placedAt(2).has_value());
        QCOMPARE(f.controller.selectedTile(), 1); // the selected tile waits for the resume
        f.controller.cancelEntry();
        QVERIFY(!f.controller.activateCell(2)); // and with nothing selected either
        QCOMPARE(f.controller.currentCell(), 0); // the focus stays off the hidden board
    }
    void aNewGameResetsSelectionAndFocus()
    {
        Fixture f(decoyRow());
        f.controller.selectTile(1);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void aNewBoardInheritsNoPendingEntry()
    {
        Fixture f;
        f.controller.typeDigit(1); // ambiguous against the 12, so it parks in the buffer
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.controller.digitBuffer(), QString());
        f.controller.typeDigit(1);
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        f.controller.setSession(nullptr); // and detaching leaves nothing behind either
        QCOMPARE(f.controller.digitBuffer(), QString());
    }
    void aControllerWithoutASessionIsInert()
    {
        BoardController controller;
        controller.selectTile(0);
        QCOMPARE(controller.selectedTile(), -1);
        QCOMPARE(controller.currentCell(), -1);
        QVERIFY(!controller.activateCell(0));
        controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(controller.currentCell(), -1);
        controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(controller.focusArea(), BoardController::FocusArea::Board);
        controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(controller.selectedTile(), -1);
        controller.typeDigit(1);
        QCOMPARE(controller.digitBuffer(), QString());
        QVERIFY(!controller.commitEntry());
        QVERIFY(!controller.clearCurrentCell());
        QVERIFY(!controller.hintCurrentCell());
        QVERIFY(cellDescription(controller, 0).isEmpty());
        QVERIFY(controller.handleKey(Qt::Key_Down, Qt::NoModifier)); // consumed
        QCOMPARE(controller.currentCell(), -1);
        QVERIFY(controller.handleKey(Qt::Key_Tab, Qt::NoModifier));
        QCOMPARE(controller.focusArea(), BoardController::FocusArea::Board);
        QVERIFY(!controller.handleKey(Qt::Key_A, Qt::NoModifier));
        QVERIFY(tileDescription(controller, 0).isEmpty());
    }

    void arrowKeysWalkTheBlanks()
    {
        Fixture f;
        QCOMPARE(f.controller.currentCell(), 2); // first blank
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 10); // the only blank below
        f.controller.moveCurrentCell(BoardController::Direction::Up);
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void arrowKeysPreferTheSameRowOrColumn()
    {
        // [9] - 4 = [5] across, 4 - 2 = [2] down. Column 2 is nearer than column 4.
        Puzzle p;
        p.width = 5;
        p.height = 5;
        p.difficulty = Difficulty::Easy;
        p.grid = QList<Cell>(25, Cell(Spacer{}));
        p.grid[0] = NumberCell{.value = 9, .given = false};
        p.grid[1] = OperatorCell{.op = Op::Sub, .given = true};
        p.grid[2] = NumberCell{.value = 4, .given = true};
        p.grid[3] = EqualsCell{};
        p.grid[4] = NumberCell{.value = 5, .given = false};
        p.grid[7] = OperatorCell{.op = Op::Sub, .given = true};
        p.grid[12] = NumberCell{.value = 2, .given = true};
        p.grid[17] = EqualsCell{};
        p.grid[22] = NumberCell{.value = 2, .given = false};
        p.equations = {Equation{{0, 1, 2, 3, 4}}, Equation{{2, 7, 12, 17, 22}}};
        p.pool = {Tile::fromNumber(5), Tile::fromNumber(2), Tile::fromNumber(9)};
        Fixture f(p);
        QCOMPARE(f.controller.currentCell(), 0);
        f.controller.moveCurrentCell(BoardController::Direction::Right);
        QCOMPARE(f.controller.currentCell(), 4); // same row, not the nearer column
        f.controller.moveCurrentCell(BoardController::Direction::Left);
        QCOMPARE(f.controller.currentCell(), 0);
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 22); // nothing below in column 0
        f.controller.moveCurrentCell(BoardController::Direction::Right);
        QCOMPARE(f.controller.currentCell(), 4);
    }
    void arrowKeysStopAtTheNearestBlankInTheLine()
    {
        Fixture f(crossPuzzle()); // blanks 10, 12 and 14 across, 2, 12 and 22 down
        QCOMPARE(f.controller.currentCell(), 2);
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 22);
        f.controller.moveCurrentCell(BoardController::Direction::Up);
        QCOMPARE(f.controller.currentCell(), 12); // not 2, further up the same column
        f.controller.moveCurrentCell(BoardController::Direction::Right);
        QCOMPARE(f.controller.currentCell(), 14);
        f.controller.moveCurrentCell(BoardController::Direction::Left);
        QCOMPARE(f.controller.currentCell(), 12); // not 10, further along the same row
    }
    void focusStaysPutWhenThereIsNoBlankThatWay()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Right);
        QCOMPARE(f.controller.currentCell(), 2);
        f.controller.moveCurrentCell(BoardController::Direction::Up);
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void movingTheFocusAbandonsAnyPendingEntry()
    {
        Fixture f;
        f.controller.selectTile(3); // the decoy 12
        f.controller.typeDigit(1); // ambiguous while both 1 and 12 are free
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        // The entry must be gone before the focus arrives at the new cell.
        QString bufferOnArrival = QStringLiteral("unset");
        connect(&f.controller, &BoardController::currentCellChanged, &f.controller, [&f, &bufferOnArrival] {
            bufferOnArrival = f.controller.digitBuffer();
        });
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 10);
        QCOMPARE(bufferOnArrival, QString());
        QCOMPARE(f.controller.digitBuffer(), QString());
        // The selected tile stays, so Enter places it in the new cell.
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(10)->tileIndex, 3);
    }
    void anUnambiguousDigitPlacesImmediately()
    {
        Fixture f;
        // Cell 2 wants 3, and only one tile starts with 3.
        f.controller.typeDigit(3);
        QCOMPARE(f.controller.digitBuffer(), QString());
        QVERIFY(f.session.position().placedAt(2).has_value());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
    }
    // Typing must not toggle off a tile the pointer already selected.
    void typingTheAlreadySelectedTilePlacesItAnyway()
    {
        Fixture f;
        f.controller.selectTile(0); // the 3, selected by pointer
        f.controller.typeDigit(3); // the same tile, named by keyboard
        QVERIFY(f.session.position().placedAt(2).has_value());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
    }
    void anAmbiguousPrefixKeepsBuffering()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Down); // cell 10, wants 4
        f.controller.typeDigit(1); // pool has 1 and 12 → ambiguous
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.session.position().placedAt(10).has_value());
    }
    void impossibleDigitsAreRejected()
    {
        Fixture f;
        f.controller.typeDigit(9); // no free tile is or starts with 9
        QCOMPARE(f.controller.digitBuffer(), QString());
        QVERIFY(!f.session.position().placedAt(2).has_value());
        f.controller.typeDigit(3); // and the rejected 9 left nothing behind
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
    }
    // One keystroke, not a whole number.
    void onlyASingleDigitCounts()
    {
        Fixture f;
        f.controller.typeDigit(12); // 12 is in the pool, but it is not a digit
        QCOMPARE(f.controller.digitBuffer(), QString());
        QVERIFY(!f.session.position().placedAt(2).has_value());
    }
    void backspaceDropsADigitBeforeClearingTheCell()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        f.controller.typeDigit(1);
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.controller.clearCurrentCell()); // eats the digit, board untouched
        QCOMPARE(f.controller.digitBuffer(), QString());
        QVERIFY(!f.controller.clearCurrentCell()); // and an empty cell is no change either
        f.controller.typeDigit(4); // unique → places
        QVERIFY(f.session.position().placedAt(10).has_value());
        QVERIFY(f.controller.clearCurrentCell()); // now it clears the cell
        QVERIFY(!f.session.position().placedAt(10).has_value());
    }
    void enterCommitsAnAmbiguousBuffer()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        f.controller.typeDigit(1);
        QVERIFY(f.controller.commitEntry()); // "1" matches the decoy tile exactly
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 1);
        QCOMPARE(f.controller.digitBuffer(), QString());
        QVERIFY(!f.controller.commitEntry()); // nothing left to commit
        QVERIFY(f.session.position().placedAt(10).has_value()); // so the tile stays put
    }
    // Enter must not toggle off a tile the pointer already selected.
    void enterAlsoPlacesTheTileThePointerAlreadySelected()
    {
        Fixture f;
        f.controller.selectTile(2); // the decoy 1, selected by pointer
        f.controller.typeDigit(1); // still ambiguous against the 12
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 1);
    }
    // Otherwise the tile would stay selected for the next click.
    void typingAtAFilledCellSelectsNothing()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Down); // cell 10, wants 4
        f.controller.typeDigit(4); // the answer goes in
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 4);
        // Both routes name a free tile, so both are refused at the placement.
        f.controller.typeDigit(3); // the digit route
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 4);
        QCOMPARE(f.controller.selectedTile(), -1);
        f.controller.typeDigit(1); // ambiguous against the 12, so it buffers
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.controller.commitEntry()); // and so does Enter
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 4);
        f.controller.selectTile(0); // a tile the pointer selected is put back as it was
        f.controller.typeDigit(1);
        QVERIFY(!f.controller.commitEntry());
        QCOMPARE(f.controller.selectedTile(), 0);
        f.controller.cancelEntry();
        QVERIFY(f.controller.clearCurrentCell()); // empty it first
        f.controller.typeDigit(1); // and the very same keystrokes work
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 1);
    }
    // A pointer-selected tile must not survive a keyboard placement.
    void placingFromTheKeyboardDeselectsThePointersTile()
    {
        Fixture f;
        f.controller.moveCurrentCell(BoardController::Direction::Down); // cell 10, wants 4
        f.controller.selectTile(0); // the 3, selected by pointer
        f.controller.typeDigit(4); // a different tile, named by keyboard
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 4);
        QCOMPARE(f.controller.selectedTile(), -1);
        f.controller.moveCurrentCell(BoardController::Direction::Up); // cell 2
        f.controller.selectTile(0); // the 3 again
        f.controller.typeDigit(1); // ambiguous against the 12, so Enter finishes it
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 1);
        QCOMPARE(f.controller.selectedTile(), -1);
    }
    void escapeCancelsEntryAndSelection()
    {
        Fixture f;
        f.controller.selectTile(0);
        f.controller.typeDigit(1);
        f.controller.cancelEntry();
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(f.controller.selectedTile(), -1);
    }
    void tabMovesTheKeyboardBetweenTheBoardAndThePool()
    {
        Fixture f;
        QSignalSpy spy(&f.controller, &BoardController::focusAreaChanged);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(spy.count(), 1);
        f.controller.setFocusArea(BoardController::FocusArea::Pool); // already there
        QCOMPARE(spy.count(), 1);
        f.controller.setFocusArea(BoardController::FocusArea::Board);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(spy.count(), 2);
    }
    // Arriving with nothing selected would leave no visible cursor.
    void arrivingAtThePoolSelectsATileToStandOn()
    {
        Fixture f;
        QCOMPARE(f.controller.selectedTile(), -1);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 0);
        // Leaving keeps it selected, so Enter on the board places it.
        f.controller.setFocusArea(BoardController::FocusArea::Board);
        QCOMPARE(f.controller.selectedTile(), 0);
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
        // A tile the pointer already selected is kept.
        f.controller.selectTile(3);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 3);
    }
    // Past used tiles, stopping at the ends.
    void theArrowsWalkThePoolPastUsedTiles()
    {
        Fixture f; // pool 3, 4, 1, 12
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 0);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 1);
        // Up and Down do not move along the pool.
        f.controller.moveTileSelection(BoardController::Direction::Down);
        QCOMPARE(f.controller.selectedTile(), 1);
        f.controller.moveTileSelection(BoardController::Direction::Up);
        QCOMPARE(f.controller.selectedTile(), 1);
        f.controller.moveTileSelection(BoardController::Direction::Left);
        QCOMPARE(f.controller.selectedTile(), 0);
        f.controller.moveTileSelection(BoardController::Direction::Left);
        QCOMPARE(f.controller.selectedTile(), 0); // the near end does not wrap
        f.controller.moveTileSelection(BoardController::Direction::Right);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 3);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 3); // nor does the far one

        // A used tile is stepped over.
        f.controller.selectTile(1); // the 4
        QVERIFY(f.controller.activateCell(2)); // wrong for this cell, but it uses the tile
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        f.controller.selectTile(0);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 2);
        f.controller.cancelEntry();
        f.controller.moveTileSelection(BoardController::Direction::Left);
        QCOMPARE(f.controller.selectedTile(), -1);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 0);
    }
    void aNewGameSendsTheKeyboardBackToTheBoard()
    {
        Fixture f;
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        f.session.newGame(Difficulty::Easy);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        // And so does losing the session.
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        f.controller.setSession(nullptr);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
    }
    void theKeyboardStaysOnTheBoardWhileThereIsNothingToPlay()
    {
        Fixture f;
        f.session.togglePause();
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(f.controller.selectedTile(), -1); // and nothing was selected on the way
        f.session.togglePause();
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        // Pausing from the pool keeps the keyboard there for the resume.
        f.session.togglePause();
        f.session.togglePause();
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);

        f.controller.setFocusArea(BoardController::FocusArea::Board);
        f.controller.typeDigit(3); // cell 2 wants the 3
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        f.controller.typeDigit(4); // and cell 10 the 4
        QCOMPARE(f.session.state(), GameSession::State::Won);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
    }
    // No decoys, so a wrongly filled board uses the whole pool.
    void theKeyboardStaysOnTheBoardWhenThePoolIsUsedUp()
    {
        Fixture f(exactPoolRow()); // blanks 0 (wants 3) and 2 (wants 4)
        f.controller.selectTile(0); // the 3…
        QVERIFY(f.controller.activateCell(2)); // …into the cell that wants the 4
        f.controller.selectTile(1); // and the 4…
        QVERIFY(f.controller.activateCell(0)); // …into the cell that wants the 3
        QCOMPARE(f.session.state(), GameSession::State::Running); // filled, wrong, still playing
        QVERIFY(f.session.position().isUsed(0));
        QVERIFY(f.session.position().isUsed(1));
        QCOMPARE(f.controller.selectedTile(), -1);

        QSignalSpy spy(&f.controller, &BoardController::focusAreaChanged);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(f.controller.selectedTile(), -1);
        // Taking one answer back opens the pool again.
        QCOMPARE(f.controller.currentCell(), 0);
        QVERIFY(f.controller.clearCurrentCell());
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 1);
    }
    void hintFillsTheFocusedCell()
    {
        Fixture f;
        f.controller.typeDigit(1); // a pending entry the hint overrules
        QVERIFY(f.controller.hintCurrentCell());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
        QCOMPARE(f.session.hintsUsed(), 1);
        QCOMPARE(f.controller.digitBuffer(), QString());
    }
    void keyboardPlayIsIgnoredWhilePaused()
    {
        Fixture f;
        f.controller.typeDigit(1); // ambiguous, so it parks in the buffer
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        f.session.togglePause();
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 2);
        f.controller.typeDigit(4);
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.controller.commitEntry());
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.controller.clearCurrentCell());
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.controller.hintCurrentCell());
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QVERIFY(!f.session.position().placedAt(2).has_value());
        f.session.togglePause(); // and on resume it all works again
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 1);
    }
    void accessibleNamesDescribePositionAndContent()
    {
        Fixture f;
        const QString blank = cellDescription(f.controller, 2);
        QVERIFY(blank.contains(QStringLiteral("1")) && blank.contains(QStringLiteral("3")));
        // An empty cell has its own wording.
        QVERIFY(blank.at(0).isLetterOrNumber());
        QVERIFY(!cellDescription(f.controller, 0).isEmpty());
        QVERIFY(cellDescription(f.controller, 6).isEmpty()); // a spacer has nothing to say
        QVERIFY(cellDescription(f.controller, 99).isEmpty()); // nor has a cell off the board
        QVERIFY(!tileDescription(f.controller, 0).isEmpty());
        QVERIFY(tileDescription(f.controller, 99).isEmpty());
    }
    void accessibleNamesSayWhichNumbersArePreset()
    {
        Puzzle open = grid();
        open.grid[0] = NumberCell{.value = 12, .given = false}; // the corner 12 becomes the player's job
        Fixture preset;
        Fixture played(open);
        played.controller.selectTile(3); // the 12 from the pool
        QVERIFY(played.controller.activateCell(0));
        QVERIFY(!cellDescription(preset.controller, 0).isEmpty());
        QVERIFY(cellDescription(preset.controller, 0) != cellDescription(played.controller, 0));
    }
    void accessibleNamesSayWhenATileIsWrong()
    {
        Fixture f;
        const QString empty = cellDescription(f.controller, 2);
        f.controller.selectTile(2); // the decoy 1, wrong for a cell that wants 3
        QVERIFY(f.controller.activateCell(2));
        const QString flagged = cellDescription(f.controller, 2);
        QVERIFY(!flagged.isEmpty());
        QVERIFY(flagged != empty);
        QVERIFY(f.controller.activateCell(2)); // take it off again
        f.settings.setErrorCheck(false);
        f.controller.selectTile(2);
        QVERIFY(f.controller.activateCell(2));
        // Only the error flag differs.
        QVERIFY(flagged != cellDescription(f.controller, 2));
    }
    void accessibleNamesSayWhenATileIsUsed()
    {
        Fixture f;
        const QString free = tileDescription(f.controller, 0);
        QVERIFY(f.controller.hintCurrentCell()); // uses the 3 on cell 2
        QVERIFY(f.session.position().isUsed(0));
        QVERIFY(tileDescription(f.controller, 0) != free);
    }
    void accessibleNamesSayWhichTileIsSelected()
    {
        Fixture f;
        const QString idle = tileDescription(f.controller, 0);
        const QString neighbour = tileDescription(f.controller, 1);
        QVERIFY(!idle.isEmpty());
        QSignalSpy changed(f.controller.pool(), &QAbstractItemModel::dataChanged);
        f.controller.selectTile(0);
        // The model reports the change.
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().at(0).value<QModelIndex>().row(), 0);
        QVERIFY(changed.first().at(2).value<QList<int>>().contains(PoolModel::DescriptionRole));
        const QString selected = tileDescription(f.controller, 0);
        QVERIFY(!selected.isEmpty());
        QVERIFY(selected != idle);
        // Only the selected tile reads differently.
        QCOMPARE(tileDescription(f.controller, 1), neighbour);
        f.controller.cancelEntry();
        QCOMPARE(tileDescription(f.controller, 0), idle);
        // Used wins over selected.
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QVERIFY(f.session.position().isUsed(0));
        QVERIFY(tileDescription(f.controller, 0) != selected);
        QVERIFY(tileDescription(f.controller, 0) != idle);
    }
    // Escape takes the same path.
    void deselectingInThePoolHandsTheKeyboardBack()
    {
        Fixture f;
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 0); // arriving selects the first free tile

        QSignalSpy spy(&f.controller, &BoardController::focusAreaChanged);
        f.controller.cancelEntry();
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(spy.count(), 1);
    }
    void aHintTakenFromThePoolHandsTheKeyboardBack()
    {
        Fixture f;
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);

        QVERIFY(f.controller.hintCurrentCell());
        QCOMPARE(f.controller.selectedTile(), -1);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(f.session.hintsUsed(), 1);
    }
    void selectingAnotherTileLeavesTheKeyboardInThePool()
    {
        Fixture f;
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        f.controller.moveTileSelection(BoardController::Direction::Right);
        QCOMPARE(f.controller.selectedTile(), 1);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
    }
    // Nothing pressed yet, so the current cell only gets the faint ring.
    void aFreshBoardHasNotEngagedTheKeyboard()
    {
        Fixture f;
        QVERIFY(!f.controller.keyboardEngaged());
        QCOMPARE(f.controller.property("keyboardEngaged").toBool(), false);
        QCOMPARE(f.controller.currentCell(), 2);
    }
    void keyboardAndPointerUseToggleTheEngagedFlag()
    {
        Fixture f;
        QSignalSpy spy(&f.controller, &BoardController::keyboardEngagedChanged);
        f.controller.noteKeyboardUse();
        QVERIFY(f.controller.keyboardEngaged());
        QCOMPARE(spy.count(), 1);
        f.controller.noteKeyboardUse(); // already engaged
        QCOMPARE(spy.count(), 1);
        f.controller.notePointerUse();
        QVERIFY(!f.controller.keyboardEngaged());
        QCOMPARE(spy.count(), 2);
        f.controller.notePointerUse();
        QCOMPARE(spy.count(), 2);
    }
    void keyboardPlayNeverDisengagesItself()
    {
        Fixture f; // blanks at 2 (wants 3) and 10 (wants 4)
        f.controller.noteKeyboardUse();
        f.controller.moveCurrentCell(BoardController::Direction::Down); // 2 → 10
        QCOMPARE(f.controller.currentCell(), 10);
        QVERIFY(f.controller.keyboardEngaged());
        f.controller.selectTile(1); // the 4
        QVERIFY(f.controller.keyboardEngaged());
        QVERIFY(f.controller.commitEntry());
        QCOMPARE(f.session.position().placedAt(10)->tile.number, 4);
        QVERIFY(f.controller.keyboardEngaged());
        f.controller.moveCurrentCell(BoardController::Direction::Up); // 10 → 2
        QCOMPARE(f.controller.currentCell(), 2);
        QVERIFY(f.controller.keyboardEngaged());
        f.controller.typeDigit(3);
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);
        QVERIFY(f.controller.keyboardEngaged());
    }
    void handleKeyMatchesTheTable_data()
    {
        QTest::addColumn<KeyRow>("row");
        const QList<KeyRow> rows = keyRows();
        for (const KeyRow &row : rows) {
            QTest::newRow(row.name) << row;
        }
    }
    void handleKeyMatchesTheTable()
    {
        QFETCH(KeyRow, row);
        Fixture f(puzzleFor(row.start));
        enterStart(f.controller, row.start, row.area);
        const KeyState before = startingState(row.start, row.area);
        QCOMPARE(f.controller.currentCell(), before.currentCell);
        QCOMPARE(f.controller.selectedTile(), before.selectedTile);
        QCOMPARE(f.controller.focusArea(), before.area);
        QCOMPARE(f.controller.digitBuffer(), before.digitBuffer);
        QCOMPARE(f.session.position().cellText(2), before.cell2Text);
        QCOMPARE(f.session.position().cellText(10), before.cell10Text);
        QVERIFY(!f.controller.keyboardEngaged());

        QCOMPARE(f.controller.handleKey(row.key, Qt::KeyboardModifiers(row.modifiers)), row.consumed);
        QCOMPARE(f.controller.currentCell(), row.currentCell);
        QCOMPARE(f.controller.selectedTile(), row.selectedTile);
        QCOMPARE(f.controller.focusArea(), row.areaAfter);
        QCOMPARE(f.controller.digitBuffer(), row.digitBuffer);
        QCOMPARE(f.session.position().cellText(2), row.cell2Text);
        QCOMPARE(f.session.position().cellText(10), row.cell10Text);
        QCOMPARE(f.controller.keyboardEngaged(), row.consumed);
    }
    // Keys stay consumed and do nothing; the window moves the focus on.
    void keysStayConsumedAndInertWhileThereIsNothingToPlay()
    {
        Fixture f;
        f.session.togglePause();
        QVERIFY(f.controller.handleKey(Qt::Key_Tab, Qt::NoModifier));
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QVERIFY(f.controller.handleKey(Qt::Key_3, Qt::NoModifier));
        QVERIFY(f.session.position().isEmpty(2));
        QVERIFY(f.controller.handleKey(Qt::Key_Down, Qt::NoModifier));
        QCOMPARE(f.controller.currentCell(), 2);
        QVERIFY(!f.controller.handleKey(Qt::Key_A, Qt::NoModifier));
        f.session.togglePause();

        f.controller.typeDigit(3);
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        f.controller.typeDigit(4);
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QVERIFY(f.controller.handleKey(Qt::Key_Tab, Qt::NoModifier));
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QVERIFY(f.controller.handleKey(Qt::Key_Backspace, Qt::NoModifier));
        QCOMPARE(f.session.state(), GameSession::State::Won);
    }
    void aHintLeavesTheKeyboardEngaged()
    {
        Fixture f;
        f.controller.noteKeyboardUse();
        QVERIFY(f.controller.hintCurrentCell());
        QVERIFY(f.controller.keyboardEngaged());
    }
    void aNewBoardLeavesTheFlagAlone()
    {
        Fixture f;
        f.controller.noteKeyboardUse();
        f.session.newGame(Difficulty::Medium);
        QVERIFY(f.controller.keyboardEngaged());
        f.session.restart();
        QVERIFY(f.controller.keyboardEngaged());
    }
    void aDroppedTileLandsInTheCellItWasDroppedOn()
    {
        Fixture f;
        QVERIFY(f.controller.dropTile(10, 1)); // the 4 onto the blank that wants it
        QCOMPARE(f.session.position().placedAt(10)->tileIndex, 1);
        QVERIFY(f.session.position().isUsed(1));
        QCOMPARE(f.controller.currentCell(), 10);
        QCOMPARE(f.controller.selectedTile(), -1);
    }
    // Click a tile, then drag it: the drop must not toggle it off.
    void anAlreadySelectedTileStillDrops()
    {
        Fixture f;
        f.controller.selectTile(1);
        QCOMPARE(f.controller.selectedTile(), 1);
        QVERIFY(f.controller.dropTile(10, 1));
        QCOMPARE(f.session.position().placedAt(10)->tileIndex, 1);
    }
    // Not even the focus may move, since Accessible.focused follows it.
    void aRefusedDropChangesNothingAtAll()
    {
        Fixture f;
        f.controller.selectTile(0);
        f.controller.moveCurrentCell(BoardController::Direction::Down); // focus to 10, which deselects
        f.controller.selectTile(3); // select the decoy 12
        const int cellBefore = f.controller.currentCell();
        QCOMPARE(cellBefore, 10);

        QSignalSpy cellSpy(&f.controller, &BoardController::currentCellChanged);
        QSignalSpy tileSpy(&f.controller, &BoardController::selectedTileChanged);
        QVERIFY(!f.controller.dropTile(0, 1)); // 0 is a given, not a blank
        QVERIFY(!f.controller.dropTile(3, 1)); // an equals cell
        QVERIFY(!f.controller.dropTile(6, 1)); // a spacer
        QVERIFY(!f.controller.dropTile(99, 1)); // off the board
        QVERIFY(!f.controller.dropTile(10, -1)); // no such tile
        QVERIFY(!f.controller.dropTile(10, 9)); // nor that one
        QCOMPARE(cellSpy.count(), 0);
        QCOMPARE(tileSpy.count(), 0);
        QCOMPARE(f.controller.currentCell(), cellBefore);
        QCOMPARE(f.controller.selectedTile(), 3);
        QVERIFY(f.session.position().isEmpty(10));
        QVERIFY(!f.session.position().isUsed(1));
    }
    // grid() has no operator blank or tile, so add them here.
    void aTileOfTheWrongKindIsRefused()
    {
        Puzzle withOperator = grid();
        withOperator.grid[1] = OperatorCell{.op = Op::Add, .given = false}; // the + becomes a blank
        withOperator.pool.append(Tile::fromOp(Op::Add)); // and gains its tile
        Fixture f(withOperator);
        f.controller.selectTile(2); // a decoy selected by an earlier click
        const int cellBefore = f.controller.currentCell();

        QVERIFY(!f.controller.dropTile(1, 0)); // the number 3 onto the operator blank
        QVERIFY(!f.controller.dropTile(2, 4)); // and the operator onto a number blank
        QVERIFY(f.session.position().isEmpty(1));
        QVERIFY(f.session.position().isEmpty(2));
        QVERIFY(!f.session.position().isUsed(0));
        QVERIFY(!f.session.position().isUsed(4));
        // The cursor and the selection are back where they were.
        QCOMPARE(f.controller.currentCell(), cellBefore);
        QCOMPARE(f.controller.selectedTile(), 2);
        // Each fits where it belongs, so the refusal was about the kind.
        QVERIFY(f.controller.dropTile(1, 4));
        QVERIFY(f.controller.dropTile(2, 0));
    }
    // Tapping a cell is the way to free it.
    void usedTilesAndFilledBlanksRefuseTheDrop()
    {
        Fixture f;
        QVERIFY(f.controller.dropTile(2, 0)); // the 3 into the cell that wants it
        QCOMPARE(f.controller.currentCell(), 2);
        // Checked before the cursor moves.
        QSignalSpy cellSpy(&f.controller, &BoardController::currentCellChanged);
        QSignalSpy tileSpy(&f.controller, &BoardController::selectedTileChanged);
        QVERIFY(!f.controller.dropTile(10, 0)); // that tile is used, and 10 is empty
        QVERIFY(!f.controller.dropTile(2, 3)); // and that cell is answered
        QCOMPARE(cellSpy.count(), 0);
        QCOMPARE(tileSpy.count(), 0);
        QCOMPARE(f.session.position().placedAt(2)->tileIndex, 0);
        QVERIFY(!f.session.position().isUsed(3));
        QCOMPARE(f.controller.currentCell(), 2);

        // Again, with the focus elsewhere.
        f.controller.moveCurrentCell(BoardController::Direction::Down); // 2 → 10
        QCOMPARE(f.controller.currentCell(), 10);
        QSignalSpy awaySpy(&f.controller, &BoardController::currentCellChanged);
        QVERIFY(!f.controller.dropTile(2, 3));
        QCOMPARE(awaySpy.count(), 0);
        QCOMPARE(f.controller.currentCell(), 10);
    }
    void aDropIsIgnoredWhileTheBoardIsNotPlayable()
    {
        Fixture f;
        const int cellBefore = f.controller.currentCell();
        f.session.togglePause();
        QSignalSpy cellSpy(&f.controller, &BoardController::currentCellChanged);
        QSignalSpy tileSpy(&f.controller, &BoardController::selectedTileChanged);
        QVERIFY(!f.controller.dropTile(10, 1));
        QVERIFY(f.session.position().isEmpty(10));
        // The cursor must not have moved on a hidden board.
        QCOMPARE(cellSpy.count(), 0);
        QCOMPARE(tileSpy.count(), 0);
        QCOMPARE(f.controller.currentCell(), cellBefore);

        BoardController orphan;
        QVERIFY(!orphan.dropTile(0, 0));
    }
    void aDropDoesNotEngageTheKeyboard()
    {
        Fixture f;
        QVERIFY(!f.controller.keyboardEngaged());
        QVERIFY(f.controller.dropTile(10, 1));
        QVERIFY(!f.controller.keyboardEngaged());
        // Nor the other way: the flag is left as it was.
        f.controller.noteKeyboardUse();
        QVERIFY(f.controller.dropTile(2, 0));
        QVERIFY(f.controller.keyboardEngaged());
    }
};

QTEST_MAIN(BoardControllerTest)
#include "boardcontrollertest.moc"
