/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "boardmodel.h"
#include "gamesession.h"
#include "poolmodel.h"
#include <QObject>
#include <QQmlEngine>

namespace KrossMath
{

/// Board interaction state: the selected pool tile and the focused cell.
class BoardController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Set by the main window")
    Q_PROPERTY(KrossMath::GameSession *session READ session NOTIFY sessionChanged)
    Q_PROPERTY(KrossMath::BoardModel *board READ board CONSTANT)
    Q_PROPERTY(KrossMath::PoolModel *pool READ pool CONSTANT)
    Q_PROPERTY(int selectedTile READ selectedTile NOTIFY selectedTileChanged)
    Q_PROPERTY(int currentCell READ currentCell NOTIFY currentCellChanged)
    Q_PROPERTY(KrossMath::BoardController::FocusArea focusArea READ focusArea WRITE setFocusArea NOTIFY focusAreaChanged)
    Q_PROPERTY(QString digitBuffer READ digitBuffer NOTIFY digitBufferChanged)
    Q_PROPERTY(bool keyboardEngaged READ keyboardEngaged NOTIFY keyboardEngagedChanged)
    Q_PROPERTY(bool viewFocused READ viewFocused NOTIFY viewFocusedChanged)
public:
    enum class Direction {
        Left,
        Right,
        Up,
        Down,
    };

    /// Where the keys go: the board or the pool.
    enum class FocusArea {
        Board,
        Pool,
    };
    Q_ENUM(FocusArea)

    explicit BoardController(QObject *parent = nullptr);

    [[nodiscard]] GameSession *session() const;
    void setSession(GameSession *session);
    [[nodiscard]] BoardModel *board() const;
    [[nodiscard]] PoolModel *pool() const;
    [[nodiscard]] int selectedTile() const;
    [[nodiscard]] int currentCell() const;
    [[nodiscard]] QString digitBuffer() const;
    [[nodiscard]] FocusArea focusArea() const;
    /// Whether the keyboard was used last; the focus ring is only drawn in full then.
    [[nodiscard]] bool keyboardEngaged() const;
    /// Whether the focus is in the game; an inactive window keeps it.
    [[nodiscard]] bool viewFocused() const;
    void setViewFocused(bool focused);
    /// Entering the pool selects the first free tile; refused if there is none.
    void setFocusArea(KrossMath::BoardController::FocusArea area);

    /// Selecting the selected tile again deselects it.
    Q_INVOKABLE void selectTile(int tileIndex);
    /// Places the selected tile, or with none selected, clears a filled cell.
    /// Returns whether the board changed.
    Q_INVOKABLE bool activateCell(int cellIndex);
    Q_INVOKABLE bool dropTile(int cellIndex, int tileIndex);
    void noteKeyboardUse();
    Q_INVOKABLE void notePointerUse();
    /// Returns whether the key was handled. Keys with Ctrl, Alt or Meta are left alone.
    Q_INVOKABLE bool handleKey(int key, Qt::KeyboardModifiers modifiers);

    /// Moves to the next blank in @p direction, in the same row or column when there is one.
    void moveCurrentCell(KrossMath::BoardController::Direction direction);
    /// Left and Right only.
    void moveTileSelection(KrossMath::BoardController::Direction direction);
    /// Places the tile as soon as the typed digits can only mean one free tile.
    void typeDigit(int digit);
    /// Places the typed number, or the selected tile. Returns whether the board changed.
    bool commitEntry();
    void cancelEntry();
    /// Removes the last typed digit, or else empties the focused cell.
    bool clearCurrentCell();
    bool hintCurrentCell();

Q_SIGNALS:
    void sessionChanged();
    void selectedTileChanged();
    void currentCellChanged();
    void digitBufferChanged();
    void focusAreaChanged();
    void keyboardEngagedChanged();
    void viewFocusedChanged();

private:
    void onBoardReset();
    void setSelectedTile(int tileIndex);
    void setCurrentCell(int cellIndex);
    void setDigitBuffer(const QString &buffer);
    void setKeyboardEngaged(bool engaged);
    [[nodiscard]] bool isPlayable() const;
    /// Restores the previous selection if the tile cannot be placed.
    bool placeFromEntry(int tileIndex);
    [[nodiscard]] int freeTileMatching(int number) const;
    /// The first free tile from @p from on, moving by @p step; -1 if none.
    [[nodiscard]] int nextFreeTile(int from, int step) const;

    GameSession *m_session = nullptr;
    BoardModel *const m_board;
    PoolModel *const m_pool;
    QString m_digitBuffer;
    int m_selectedTile = -1;
    int m_currentCell = -1;
    FocusArea m_focusArea = FocusArea::Board;
    bool m_keyboardEngaged = false;
    bool m_viewFocused = true;
};

}
