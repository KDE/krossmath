/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardcontroller.h"

#include <optional>

namespace KrossMath
{

BoardController::BoardController(QObject *parent)
    : QObject(parent)
    , m_board(new BoardModel(this))
    , m_pool(new PoolModel(this))
{
}

BoardModel *BoardController::board() const
{
    return m_board;
}

PoolModel *BoardController::pool() const
{
    return m_pool;
}

GameSession *BoardController::session() const
{
    return m_session;
}

void BoardController::setSession(GameSession *session)
{
    if (m_session == session) {
        return;
    }
    if (m_session) {
        disconnect(m_session, &GameSession::positionReset, this, &BoardController::onBoardReset);
    }
    m_session = session;
    m_board->setSession(m_session);
    m_pool->setSession(m_session);
    if (m_session) {
        connect(m_session, &GameSession::positionReset, this, &BoardController::onBoardReset);
        onBoardReset();
    } else {
        cancelEntry();
        setCurrentCell(-1);
    }
    Q_EMIT sessionChanged();
}

int BoardController::selectedTile() const
{
    return m_selectedTile;
}

int BoardController::currentCell() const
{
    return m_currentCell;
}

QString BoardController::digitBuffer() const
{
    return m_digitBuffer;
}

BoardController::FocusArea BoardController::focusArea() const
{
    return m_focusArea;
}

bool BoardController::keyboardEngaged() const
{
    return m_keyboardEngaged;
}

bool BoardController::viewFocused() const
{
    return m_viewFocused;
}

void BoardController::setViewFocused(bool focused)
{
    if (m_viewFocused == focused) {
        return;
    }
    m_viewFocused = focused;
    Q_EMIT viewFocusedChanged();
}

void BoardController::setFocusArea(FocusArea area)
{
    if (m_focusArea == area) {
        return;
    }
    if (area == FocusArea::Pool) {
        if (!isPlayable()) {
            return;
        }
        if (m_selectedTile < 0) {
            const int first = nextFreeTile(0, 1);
            if (first < 0) {
                return;
            }
            setSelectedTile(first);
        }
    }
    m_focusArea = area;
    Q_EMIT focusAreaChanged();
}

void BoardController::selectTile(int tileIndex)
{
    if (!m_session) {
        return;
    }
    if (tileIndex == m_selectedTile) {
        setSelectedTile(-1);
        return;
    }
    const GamePosition &position = m_session->position();
    if (position.isUsed(tileIndex)) {
        return;
    }
    setSelectedTile(tileIndex);
}

bool BoardController::activateCell(int cellIndex)
{
    if (!isPlayable()) {
        return false;
    }
    const GamePosition &position = m_session->position();
    if (!position.isBlank(cellIndex)) {
        return false;
    }
    setDigitBuffer(QString());
    if (m_selectedTile >= 0) {
        if (!m_session->place(cellIndex, m_selectedTile)) {
            return false;
        }
        setSelectedTile(-1);
        setCurrentCell(cellIndex);
        return true;
    }
    if (position.isEmpty(cellIndex)) {
        setCurrentCell(cellIndex);
        return false;
    }
    const bool cleared = m_session->clearCell(cellIndex);
    setCurrentCell(cellIndex);
    return cleared;
}

bool BoardController::dropTile(int cellIndex, int tileIndex)
{
    if (!isPlayable()) {
        return false;
    }
    const GamePosition &position = m_session->position();
    if (position.isUsed(tileIndex)) {
        return false;
    }
    // Before moving focus, so a screen reader does not announce the refused cell.
    if (!position.isEmpty(cellIndex)) {
        return false;
    }
    const int previous = m_currentCell;
    setCurrentCell(cellIndex);
    if (placeFromEntry(tileIndex)) {
        return true;
    }
    setCurrentCell(previous);
    return false;
}

void BoardController::noteKeyboardUse()
{
    setKeyboardEngaged(true);
}

void BoardController::notePointerUse()
{
    setKeyboardEngaged(false);
}

bool BoardController::handleKey(int key, Qt::KeyboardModifiers modifiers)
{
    if (modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
        return false;
    }
    std::optional<Direction> direction;
    switch (key) {
    case Qt::Key_Left:
        direction = Direction::Left;
        break;
    case Qt::Key_Right:
        direction = Direction::Right;
        break;
    case Qt::Key_Up:
        direction = Direction::Up;
        break;
    case Qt::Key_Down:
        direction = Direction::Down;
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
    case Qt::Key_Escape:
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
        break;
    default:
        if (key < Qt::Key_0 || key > Qt::Key_9) {
            return false;
        }
    }
    noteKeyboardUse();
    const bool inPool = m_focusArea == FocusArea::Pool;
    if (direction) {
        if (inPool) {
            moveTileSelection(*direction);
        } else {
            moveCurrentCell(*direction);
        }
        return true;
    }
    switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        commitEntry();
        break;
    case Qt::Key_Escape:
        cancelEntry();
        return true;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        // Shift+Tab arrives as Backtab on X11.
        setFocusArea(inPool ? FocusArea::Board : FocusArea::Pool);
        return true;
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
        clearCurrentCell();
        break;
    default:
        typeDigit(key - Qt::Key_0);
        break;
    }
    if (inPool) {
        setFocusArea(FocusArea::Board);
    }
    return true;
}

void BoardController::moveCurrentCell(Direction direction)
{
    if (!isPlayable() || m_currentCell < 0) {
        return;
    }
    const GamePosition &position = m_session->position();
    const int columns = position.columns();
    if (columns <= 0) {
        return;
    }
    const bool vertical = direction == Direction::Up || direction == Direction::Down;
    const int forward = direction == Direction::Right || direction == Direction::Down ? 1 : -1;
    const int fromAlong = vertical ? m_currentCell / columns : m_currentCell % columns;
    const int fromAcross = vertical ? m_currentCell % columns : m_currentCell / columns;
    // Distance across the arrow's axis decides, so the same row or column comes first; distance along it breaks ties.
    int target = -1;
    int nearestAlong = 0;
    int nearestAcross = 0;
    const QList<int> blanks = position.blankCells();
    for (const int candidate : blanks) {
        const int along = forward * ((vertical ? candidate / columns : candidate % columns) - fromAlong);
        if (along <= 0) {
            continue;
        }
        const int across = qAbs((vertical ? candidate % columns : candidate / columns) - fromAcross);
        if (target < 0 || across < nearestAcross || (across == nearestAcross && along < nearestAlong)) {
            target = candidate;
            nearestAlong = along;
            nearestAcross = across;
        }
    }
    if (target < 0) {
        return;
    }
    setDigitBuffer(QString());
    setCurrentCell(target);
}

void BoardController::moveTileSelection(Direction direction)
{
    // The pool does not know how the view wraps it, so Up and Down do nothing.
    if (!isPlayable() || direction == Direction::Up || direction == Direction::Down) {
        return;
    }
    const int step = direction == Direction::Right ? 1 : -1;
    const int next = nextFreeTile(m_selectedTile + step, step);
    if (next >= 0) {
        setSelectedTile(next);
    }
}

void BoardController::typeDigit(int digit)
{
    if (!isPlayable() || digit < 0 || digit > 9 || m_currentCell < 0) {
        return;
    }
    const QString candidate = m_digitBuffer + QString::number(digit);
    // Wait for more digits while a longer free number starts with these.
    const GamePosition &position = m_session->position();
    for (int i = 0; i < position.poolSize(); ++i) {
        const std::optional<Tile> tile = position.tileAt(i);
        if (position.isUsed(i) || tile->kind != Tile::Kind::Number) {
            continue;
        }
        const QString text = tile->text();
        if (text.size() > candidate.size() && text.startsWith(candidate)) {
            setDigitBuffer(candidate);
            return;
        }
    }
    setDigitBuffer(QString());
    const int exact = freeTileMatching(candidate.toInt());
    if (exact < 0) {
        return;
    }
    placeFromEntry(exact);
}

bool BoardController::commitEntry()
{
    if (!isPlayable() || m_currentCell < 0) {
        return false;
    }
    if (m_digitBuffer.isEmpty()) {
        return m_selectedTile >= 0 && activateCell(m_currentCell);
    }
    const int exact = freeTileMatching(m_digitBuffer.toInt());
    setDigitBuffer(QString());
    if (exact < 0) {
        return false;
    }
    return placeFromEntry(exact);
}

void BoardController::cancelEntry()
{
    setDigitBuffer(QString());
    setSelectedTile(-1);
}

bool BoardController::clearCurrentCell()
{
    if (!isPlayable() || m_currentCell < 0) {
        return false;
    }
    if (!m_digitBuffer.isEmpty()) {
        setDigitBuffer(m_digitBuffer.left(m_digitBuffer.size() - 1));
        return false;
    }
    if (m_session->position().isEmpty(m_currentCell)) {
        return false;
    }
    return m_session->clearCell(m_currentCell);
}

bool BoardController::hintCurrentCell()
{
    if (!isPlayable() || m_currentCell < 0) {
        return false;
    }
    cancelEntry();
    return m_session->hint(m_currentCell);
}

void BoardController::onBoardReset()
{
    cancelEntry();
    const QList<int> blanks = m_session->position().blankCells();
    setCurrentCell(blanks.isEmpty() ? -1 : blanks.first());
}

void BoardController::setSelectedTile(int tileIndex)
{
    if (m_selectedTile == tileIndex) {
        return;
    }
    m_selectedTile = tileIndex;
    m_pool->setSelectedTile(tileIndex);
    Q_EMIT selectedTileChanged();
    // With nothing selected the pool has no cursor, so focus returns to the board.
    if (tileIndex < 0 && m_focusArea == FocusArea::Pool) {
        setFocusArea(FocusArea::Board);
    }
}

void BoardController::setCurrentCell(int cellIndex)
{
    if (m_currentCell == cellIndex) {
        return;
    }
    m_currentCell = cellIndex;
    Q_EMIT currentCellChanged();
}

void BoardController::setDigitBuffer(const QString &buffer)
{
    if (m_digitBuffer == buffer) {
        return;
    }
    m_digitBuffer = buffer;
    Q_EMIT digitBufferChanged();
}

void BoardController::setKeyboardEngaged(bool engaged)
{
    if (m_keyboardEngaged == engaged) {
        return;
    }
    m_keyboardEngaged = engaged;
    Q_EMIT keyboardEngagedChanged();
}

bool BoardController::isPlayable() const
{
    return m_session && m_session->state() == GameSession::State::Running;
}

bool BoardController::placeFromEntry(int tileIndex)
{
    const int previous = m_selectedTile;
    setSelectedTile(tileIndex);
    if (activateCell(m_currentCell)) {
        return true;
    }
    // Otherwise the tile would stay selected for the next click.
    setSelectedTile(previous);
    return false;
}

int BoardController::freeTileMatching(int number) const
{
    return m_session->position().findFree(Tile::fromNumber(number));
}

int BoardController::nextFreeTile(int from, int step) const
{
    const GamePosition &position = m_session->position();
    for (int i = from; i >= 0 && i < position.poolSize(); i += step) {
        if (!position.isUsed(i)) {
            return i;
        }
    }
    return -1;
}

}

#include "moc_boardcontroller.cpp"
