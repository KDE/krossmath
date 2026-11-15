/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "mainwindow.h"
#include "boardcontroller.h"
#include "boardtheme.h"
#include "cannedpuzzleprovider.h"
#include "difficultymapping.h"
#include "gametext.h"
#include "generator.h"
#include "generatorprovider.h"
#include "qmltesthelpers.h"
#include "scoring.h"
#include "sessionstore.h"
#include "testpuzzles.h"
#include <KActionCollection>
#include <KColorScheme>
#include <KConfigDialog>
#include <KConfigGroup>
#include <KCoreConfigSkeleton>
#include <KGameDifficulty>
#include <KGameHighScoreDialog>
#include <KLocalizedString>
#include <KMessageWidget>
#include <KSharedConfig>
#include <QAbstractButton>
#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QPushButton>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTest>
#include <QTimer>
#include <QToolBar>
#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

using namespace KrossMath;
using namespace KrossMathTest;

namespace
{
/// In scene coordinates, where mouse events land.
QPoint centreOf(const QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

/// The window as main() builds it.
class AppWindow : public MainWindow
{
public:
    AppWindow()
        : MainWindow(std::make_unique<GeneratorProvider>())
    {
    }
};

/// Exactly one, so assertions cannot silently switch objects.
template<typename T>
T *onlyChild(QObject *parent)
{
    const QList<T *> found = parent->findChildren<T *>();
    return found.size() == 1 ? found.first() : nullptr;
}

/// Not a QObject child of the window, so found through the board's root.
GameSession *sessionOf(MainWindow &window)
{
    auto *view = onlyChild<QQuickWidget>(&window);
    QQuickItem *root = view ? view->rootObject() : nullptr;
    return root ? root->property("session").value<GameSession *>() : nullptr;
}

/// Generation is asynchronous.
[[nodiscard]] bool waitUntilRunning(GameSession *session)
{
    return QTest::qWaitFor(
        [session] {
            return session->state() == GameSession::State::Running;
        },
        15000);
}

GameSession *runningSession(MainWindow &window)
{
    GameSession *session = sessionOf(window);
    return session && waitUntilRunning(session) ? session : nullptr;
}

/// Answers every dialog the window opens and records its title and text.
/// Closes each one, or clicks the button with the given label.
class ModalCloser : public QObject
{
public:
    explicit ModalCloser(QString buttonLabel = QString())
        : m_buttonLabel(std::move(buttonLabel))
    {
        m_timer.setInterval(20);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            QWidget *modal = QApplication::activeModalWidget();
            if (!modal) {
                return;
            }
            m_titles.append(modal->windowTitle());
            QStringList body;
            const QList<QLabel *> labels = modal->findChildren<QLabel *>();
            for (QLabel *label : labels) {
                if (!label->text().isEmpty()) {
                    body.append(label->text());
                }
                if (label->font().bold()) {
                    m_boldTexts.append(label->text());
                }
            }
            m_bodies.append(body.join(QLatin1Char('\n')));
            const QList<QAbstractButton *> buttons = modal->findChildren<QAbstractButton *>();
            for (QAbstractButton *button : buttons) {
                if (!m_buttonLabel.isEmpty() && KLocalizedString::removeAcceleratorMarker(button->text()) == m_buttonLabel) {
                    // Before the click, which may never return.
                    m_pressed.append(modal->windowTitle());
                    button->click();
                    return;
                }
            }
            modal->close();
        });
        m_timer.start();
    }
    [[nodiscard]] QStringList titles() const
    {
        return m_titles;
    }
    [[nodiscard]] QStringList bodies() const
    {
        return m_bodies;
    }
    /// Dialogs answered with the given label, not just closed.
    [[nodiscard]] QStringList pressed() const
    {
        return m_pressed;
    }
    /// The high score table shows the latest entry in bold.
    [[nodiscard]] QStringList boldTexts() const
    {
        return m_boldTexts;
    }

private:
    QTimer m_timer;
    QString m_buttonLabel;
    QStringList m_titles;
    QStringList m_bodies;
    QStringList m_pressed;
    QStringList m_boldTexts;
};

/// Announcements made to screen readers: the object and the message.
QList<std::pair<QObject *, QString>> &announcements()
{
    static QList<std::pair<QObject *, QString>> made;
    return made;
}

/// Records every announcement and passes nothing on.
void recordAnnouncements(QAccessibleEvent *event)
{
    if (event->type() == QAccessible::Announcement) {
        announcements().append({event->object(), static_cast<QAccessibleAnnouncementEvent *>(event)->message()});
    }
}

bool isBlank(const QQuickItem *cell)
{
    return cell->property("blank").toBool();
}

/// Its drop ring cannot be confused with the focus ring.
bool isUnfocusedBlank(const QQuickItem *cell)
{
    return isBlank(cell) && !cell->property("current").toBool();
}

/// Takes no drop.
bool isGiven(const QQuickItem *cell)
{
    return !isBlank(cell) && !cell->property("spacer").toBool();
}

bool isCurrent(const QQuickItem *cell)
{
    return cell->property("current").toBool();
}

QQuickItem *firstCell(QQuickItem *boardView, bool (*wanted)(const QQuickItem *))
{
    const QList<QQuickItem *> cells = cellsIn(boardView);
    for (QQuickItem *cell : cells) {
        if (wanted(cell)) {
            return cell;
        }
    }
    return nullptr;
}

/// A free tile that fits @p dropKey. The last one, since a lost drag source reads as index 0.
QQuickItem *anyFreeTile(QQuickItem *tilePool, const QString &dropKey = QString())
{
    const QList<QQuickItem *> tiles = tilesIn(tilePool);
    QQuickItem *last = nullptr;
    for (QQuickItem *tile : tiles) {
        if (tile->property("used").toBool()) {
            continue;
        }
        if (dropKey.isEmpty() || tile->property("tileKey").toString() == dropKey) {
            last = tile;
        }
    }
    return last;
}

/// Focuses @p start, then tabs through the window to the board.
bool tabFromTheStatusBarInto(QWidget *start, QQuickWidget *view, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    start->setFocus(Qt::MouseFocusReason);
    for (int step = 0; step < 12 && QApplication::focusWidget() != view; ++step) {
        QWidget *current = QApplication::focusWidget();
        if (!current) {
            return false;
        }
        QTest::keyClick(current, Qt::Key_Tab, modifiers);
    }
    return QApplication::focusWidget() == view;
}

/// The widget Tab (or Shift+Tab) reaches from @p from, as QWidget::focusNextPrevChild() picks it.
QWidget *nextTabStop(QWidget *from, bool forward)
{
    for (QWidget *w = forward ? from->nextInFocusChain() : from->previousInFocusChain(); w != from;
         w = forward ? w->nextInFocusChain() : w->previousInFocusChain()) {
        if ((w->focusPolicy() & Qt::TabFocus) && w->isVisibleTo(from->window()) && w->isEnabled()) {
            return w;
        }
    }
    return nullptr;
}

/// What the pointer and keyboard tests use from a shown window.
struct ShownBoard {
    GameSession *session = nullptr;
    QQuickWidget *view = nullptr;
    QQuickItem *boardView = nullptr;
    QQuickItem *tilePool = nullptr;
};

/// Shows @p window and waits until its game runs and the board is laid out.
std::optional<ShownBoard> showBoard(MainWindow &window)
{
    window.show();
    if (!QTest::qWaitForWindowActive(&window)) {
        return std::nullopt;
    }
    ShownBoard shown;
    shown.session = runningSession(window);
    shown.view = onlyChild<QQuickWidget>(&window);
    if (!shown.session || !shown.view) {
        return std::nullopt;
    }
    shown.boardView = shown.view->rootObject()->findChild<QQuickItem *>(QStringLiteral("boardView"));
    shown.tilePool = shown.view->rootObject()->findChild<QQuickItem *>(QStringLiteral("tilePool"));
    if (!shown.boardView || !shown.tilePool) {
        return std::nullopt;
    }
    // The scene is laid out on the first polish, not on show().
    const bool laidOut = QTest::qWaitFor([&shown] {
        return shown.tilePool->height() > 0;
    });
    return laidOut ? std::optional(shown) : std::nullopt;
}

/// Found by name, not by glyph.
QQuickItem *refusalCueOf(QQuickItem *proxy)
{
    return proxy ? proxy->findChild<QQuickItem *>(QStringLiteral("refusalCue")) : nullptr;
}

/// Pins the animation factor; at 0 a refused proxy would snap home.
[[nodiscard]] auto pinnedAnimationFactor(double factor)
{
    KConfigGroup kde(KSharedConfig::openConfig(QStringLiteral("kdeglobals")), QStringLiteral("KDE"));
    kde.writeEntry(QStringLiteral("AnimationDurationFactor"), factor);
    kde.sync();
    return qScopeGuard([kde]() mutable {
        kde.deleteEntry(QStringLiteral("AnimationDurationFactor"));
        kde.sync();
    });
}

/// Every mapped role gets its own colour, so a swapped mapping shows.
QPalette distinctPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x10, 0x11, 0x12));
    pal.setColor(QPalette::Base, QColor(0x20, 0x21, 0x22));
    pal.setColor(QPalette::AlternateBase, QColor(0x30, 0x31, 0x32));
    pal.setColor(QPalette::Button, QColor(0x70, 0x71, 0x72));
    return pal;
}

/// Like BreezeClassic, where Window, Button and AlternateBase share one colour; Base too.
QPalette collidingPalette()
{
    QPalette pal = distinctPalette();
    const QColor flat(0xef, 0xf0, 0xf1);
    pal.setColor(QPalette::Window, flat);
    pal.setColor(QPalette::Base, flat);
    pal.setColor(QPalette::AlternateBase, flat);
    pal.setColor(QPalette::Button, flat);
    return pal;
}

/// Solves the puzzle by hinting every blank.
void solveWithHints(GameSession *session)
{
    const QList<int> blanks = session->position().blankCells();
    for (int cell : blanks) {
        session->hint(cell);
    }
}

/// Fills the board wrongly by swapping two blanks' answers. False if there is no such pair.
bool fillWrongly(GameSession *session)
{
    const QList<int> blanks = session->position().blankCells();
    for (int i = 0; i < blanks.size(); ++i) {
        for (int j = i + 1; j < blanks.size(); ++j) {
            const auto first = session->position().solutionTile(blanks.at(i));
            const auto second = session->position().solutionTile(blanks.at(j));
            if (!first || !second || *first == *second) {
                continue;
            }
            session->place(blanks.at(i), session->position().findFree(*second));
            session->place(blanks.at(j), session->position().findFree(*first));
            for (int cell : blanks) {
                if (session->position().isEmpty(cell)) {
                    session->hint(cell);
                }
            }
            return session->position().isComplete() && !session->position().isSolved();
        }
    }
    return false;
}

/// A fixed Easy puzzle, since some seeds have no wrong full board.
[[nodiscard]] bool putTheKnownPuzzleOnTheBoard(GameSession *session)
{
    const auto puzzle = generate(Difficulty::Easy, 1);
    if (!puzzle) {
        return false;
    }
    session->restoreState(saveOf(*puzzle));
    return session->state() == GameSession::State::Running;
}

/// Closes the window without hiding it or quitting the application.
void sendCloseEvent(MainWindow &window)
{
    QCloseEvent event;
    QApplication::sendEvent(&window, &event);
}

/// Sets the error check through the settings dialog.
[[nodiscard]] bool setErrorCheck(MainWindow &window, bool on)
{
    QAction *configure = window.actionCollection()->action(QStringLiteral("options_configure"));
    if (!configure) {
        return false;
    }
    configure->trigger();
    auto *dialog = window.findChild<KConfigDialog *>();
    auto *check = dialog ? dialog->findChild<QCheckBox *>(QStringLiteral("kcfg_ErrorCheck")) : nullptr;
    if (!check) {
        return false;
    }
    check->setChecked(on);
    dialog->button(QDialogButtonBox::Ok)->click();
    return true;
}

/// Restores the shared difficulty at scope exit; it is a process-wide singleton.
[[nodiscard]] auto levelRestorer()
{
    return qScopeGuard([] {
        KGameDifficulty *difficulty = KGameDifficulty::global();
        difficulty->setGameRunning(false);
        if (!difficulty->levels().isEmpty()) {
            difficulty->select(difficulty->levels().constFirst());
        }
    });
}

/// Reads the table with the same fields and group the window writes.
[[nodiscard]] int highScoreInTheTable(QWidget *parent)
{
    KGameHighScoreDialog table(KGameHighScoreDialog::Name | KGameHighScoreDialog::Date | KGameHighScoreDialog::Time, parent);
    table.initFromDifficulty(KGameDifficulty::global());
    return table.highScore();
}
}

class MainWindowTest : public QObject
{
    Q_OBJECT

    QPalette m_originalPalette;
    QAccessible::UpdateHandler m_previousUpdateHandler = nullptr;
    bool m_updateHandlerReplaced = false;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(QStringLiteral("krossmath"));
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("krossmath"));
        QApplication::setFont(QFont(QApplication::font().family(), 10));
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/kxmlgui5/krossmath/krossmathui.rc"));
        m_originalPalette = QApplication::palette();
    }

    void cleanup()
    {
        // The application palette is global.
        QApplication::setPalette(m_originalPalette);
        if (m_updateHandlerReplaced) {
            QAccessible::installUpdateHandler(m_previousUpdateHandler);
            m_updateHandlerReplaced = false;
        }
        // select() asks for confirmation while a game is marked running.
        KGameDifficulty::global()->setGameRunning(false);
        // Also the score table, the settings, the level and the save.
        auto config = KSharedConfig::openConfig();
        const QStringList groups = config->groupList();
        for (const QString &group : groups) {
            if (group.startsWith(QLatin1String("KHighscore"))) {
                config->deleteGroup(group);
            }
        }
        config->deleteGroup(QStringLiteral("Gameplay"));
        config->deleteGroup(QStringLiteral("KgDifficulty"));
        config->sync();
        const KSharedConfig::Ptr state = KSharedConfig::openStateConfig();
        state->deleteGroup(QStringLiteral("Session"));
        state->sync();
    }

    // The module and type names are only checked at run time.
    void theBoardLoadsFromItsModule()
    {
        AppWindow window;
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(view);
        QVERIFY2(view->errors().isEmpty(), qPrintable(view->errors().value(0).toString()));
        QCOMPARE(view->status(), QQuickWidget::Ready);
        QVERIFY(view->rootObject());
    }

    void theBoardIsInsideTheCentralWidget()
    {
        AppWindow window;
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(view);
        QVERIFY(window.centralWidget());
        // isAncestorOf() is also true for the widget itself.
        QVERIFY2(window.centralWidget() != view, "the board shares a container with the notice shown above it");
        QVERIFY(window.centralWidget()->isAncestorOf(view));
    }

    void theRootTakesTheWindowsCollaborators()
    {
        AppWindow window;
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(view);
        QQuickItem *root = view->rootObject();
        QVERIFY(root);

        auto *session = sessionOf(window);
        auto *controller = onlyChild<BoardController>(&window);
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(session);
        QVERIFY(controller);
        QVERIFY(theme);

        QCOMPARE(controller->session(), session);
        QCOMPARE(root->property("controller").value<BoardController *>(), controller);
        QCOMPARE(root->property("theme").value<BoardTheme *>(), theme);
    }

    // Every source role differs, so a swapped pair fails.
    void everyPaletteRoleReachesTheTheme()
    {
        const QPalette pal = distinctPalette();
        QApplication::setPalette(pal);
        AppWindow window;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);

        QCOMPARE(theme->cellColor(), pal.color(QPalette::Base));
        QCOMPARE(theme->givenColor(), pal.color(QPalette::AlternateBase));
        // Not palette roles, so compared against the scheme's colours.
        QCOMPARE(theme->errorColor(), QColor(0xda, 0x44, 0x53));
        QCOMPARE(theme->hoverColor(), QColor(0x93, 0xce, 0xe9));
        QCOMPARE(theme->tileColor(), pal.color(QPalette::Button));
    }

    // The theme's colours and the board's own palette both.
    void theBoardFollowsTheApplicationPalette()
    {
        QApplication::setPalette(distinctPalette());
        AppWindow window;
        auto *theme = onlyChild<BoardTheme>(&window);
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(theme);
        QVERIFY(view);
        QCOMPARE(view->rootObject()->property("color").value<QColor>(), QColor(0x10, 0x11, 0x12));

        QPalette next = distinctPalette();
        next.setColor(QPalette::Window, QColor(0x0a, 0x0b, 0x0c));
        next.setColor(QPalette::Base, QColor(0xa0, 0xa1, 0xa2));
        QApplication::setPalette(next);

        QTRY_COMPARE(view->rootObject()->property("color").value<QColor>(), QColor(0x0a, 0x0b, 0x0c));
        QTRY_COMPARE(theme->cellColor(), QColor(0xa0, 0xa1, 0xa2));
    }

    void theWindowStartsAGame()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QCOMPARE(session->position().puzzle().difficulty, Difficulty::Easy);
        QCOMPARE(session->position().cellCount(), 25);
        QCOMPARE(session->position().columns(), 5);
    }

    // QWidget::event() would turn Tab into a focus chain move.
    void tabMovesTheKeyboardFocusBetweenTheBoardAndThePool()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        view->setFocus();
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);

        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        // The board took the key, so the focus never left the game.
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(view));

        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(view));
    }

    // HIG: every control must be reachable by keyboard, so the board and the pool are two stops in the window's chain.
    void tabFromThePoolAndBacktabFromTheBoardLeaveTheGame_data()
    {
        QTest::addColumn<int>("backtab");
        QTest::newRow("shift+tab") << static_cast<int>(Qt::Key_Tab);
        QTest::newRow("backtab") << static_cast<int>(Qt::Key_Backtab);
    }
    void tabFromThePoolAndBacktabFromTheBoardLeaveTheGame()
    {
        QFETCH(int, backtab);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        QVERIFY(controller);
        QWidget *next = nextTabStop(view, true);
        QWidget *previous = nextTabStop(view, false);
        QVERIFY(next);
        QVERIFY(previous);
        // Different stops, so a wrong direction shows.
        QVERIFY(next != previous);
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Down);
        QVERIFY(controller->keyboardEngaged());

        QTest::keyClick(view, Qt::Key(backtab), Qt::ShiftModifier);
        QCOMPARE(QApplication::focusWidget(), previous);
        QCOMPARE(controller->focusArea(), BoardController::FocusArea::Board);
        // One focus ring: the board drops its own.
        QVERIFY(!controller->keyboardEngaged());

        view->setFocus();
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        // Back from the pool stays in the game, whichever way Shift+Tab arrives.
        QTest::keyClick(view, Qt::Key(backtab), Qt::ShiftModifier);
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(view));
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), next);
        QVERIFY(!controller->keyboardEngaged());
    }

    // Like a list view: the selection stays, faded, while the focus is elsewhere in the window.
    void theSelectedTileFadesWhileTheFocusIsOutsideTheGame_data()
    {
        QTest::addColumn<int>("reason");
        QTest::addColumn<bool>("fades");
        QTest::newRow("click elsewhere") << static_cast<int>(Qt::MouseFocusReason) << true;
        QTest::newRow("other window") << static_cast<int>(Qt::ActiveWindowFocusReason) << false;
        QTest::newRow("menu") << static_cast<int>(Qt::PopupFocusReason) << false;
        QTest::newRow("menu bar") << static_cast<int>(Qt::MenuBarFocusReason) << true;
    }
    void theSelectedTileFadesWhileTheFocusIsOutsideTheGame()
    {
        QFETCH(int, reason);
        QFETCH(bool, fades);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        QVERIFY(controller);
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        QQuickItem *tile = tilesIn(tilePool).value(controller->selectedTile());
        QObject *border = borderOf(faceOf(tile));
        QVERIFY(border);
        QCOMPARE(border->property("color").value<QColor>().alpha(), 255);

        QTest::keyClick(view, Qt::Key_Tab);
        QVERIFY(QApplication::focusWidget() != view);
        QVERIFY(!controller->viewFocused());
        QVERIFY(tile->property("selected").toBool());
        QCOMPARE(border->property("color").value<QColor>().alpha(), 102);

        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab, Qt::ShiftModifier);
        QTRY_COMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        QVERIFY(controller->viewFocused());
        QCOMPARE(border->property("color").value<QColor>().alpha(), 255);

        QFocusEvent left(QEvent::FocusOut, Qt::FocusReason(reason));
        QCoreApplication::sendEvent(view, &left);
        QCOMPARE(controller->viewFocused(), !fades);
        // The focus ring goes with the focus, on the board as in the pool.
        QCOMPARE(controller->keyboardEngaged(), !fades);
        QCOMPARE(border->property("color").value<QColor>().alpha(), fades ? 102 : 255);
    }

    // Paused, the scene never sees the key; with a full board it sees it and refuses.
    void tabFromTheBoardGoesOnWhenThePoolCannotTakeTheFocus_data()
    {
        QTest::addColumn<bool>("paused");
        QTest::newRow("paused") << true;
        QTest::newRow("no free tile") << false;
    }
    void tabFromTheBoardGoesOnWhenThePoolCannotTakeTheFocus()
    {
        QFETCH(bool, paused);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        if (paused) {
            session->togglePause();
        } else {
            QVERIFY(putTheKnownPuzzleOnTheBoard(session));
            QVERIFY(fillWrongly(session));
            QCOMPARE(session->state(), GameSession::State::Running);
        }
        // After the setup: a full board shows a notice that can take the focus too.
        QWidget *next = nextTabStop(view, true);
        QVERIFY(next);
        view->setFocus();

        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), next);
    }

    void clickingTheBoardTakesTheKeyboardBackFromThePool()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        QQuickItem *blank = firstCell(boardView, isBlank);
        QVERIFY(blank);
        view->setFocus();

        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);

        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, centreOf(blank));
        // Make sure the click landed before checking the focus.
        QVERIFY2(!blank->property("text").toString().isEmpty(), "the click must land on the blank it was aimed at");
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);

        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->quickWindow()->activeFocusItem(), tilePool);
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);
    }

    // Tab enters at the first stop and Shift+Tab at the last. A canned puzzle, so the digit stays buffered.
    void tabFromTheStatusBarEntersAtTheBoardAndBacktabAtThePool_data()
    {
        QTest::addColumn<bool>("leftInThePool");
        QTest::addColumn<bool>("clickedACellFirst");
        QTest::addColumn<int>("modifiers");
        QTest::addColumn<QString>("arrivesAt");
        QTest::newRow("tab") << false << false << static_cast<int>(Qt::NoModifier) << QStringLiteral("boardView");
        QTest::newRow("tab after the pool") << true << false << static_cast<int>(Qt::NoModifier) << QStringLiteral("boardView");
        QTest::newRow("backtab") << false << false << static_cast<int>(Qt::ShiftModifier) << QStringLiteral("tilePool");
        QTest::newRow("after pointer") << false << true << static_cast<int>(Qt::NoModifier) << QStringLiteral("boardView");
    }
    void tabFromTheStatusBarEntersAtTheBoardAndBacktabAtThePool()
    {
        QFETCH(bool, leftInThePool);
        QFETCH(bool, clickedACellFirst);
        QFETCH(int, modifiers);
        QFETCH(QString, arrivesAt);

        MainWindow window(std::make_unique<CannedPuzzleProvider>(grid()));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        auto *selector = onlyChild<QComboBox>(&window);
        QVERIFY(controller);
        QVERIFY(selector);
        QQuickItem *expected = view->rootObject()->findChild<QQuickItem *>(arrivesAt);
        QVERIFY(expected);
        view->setFocus();

        if (leftInThePool) {
            QTest::keyClick(view, Qt::Key_Tab);
            QCOMPARE(controller->focusArea(), BoardController::FocusArea::Pool);
            QVERIFY(controller->selectedTile() >= 0);
        }
        if (clickedACellFirst) {
            QQuickItem *blank = firstCell(boardView, isBlank);
            QVERIFY(blank);
            QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, centreOf(blank));
            QVERIFY2(blank->property("current").toBool(), "the click must land on the blank it was aimed at");
            QVERIFY(!controller->keyboardEngaged());
        }

        QVERIFY(tabFromTheStatusBarInto(selector, view, Qt::KeyboardModifiers(modifiers)));
        QTRY_COMPARE(view->quickWindow()->activeFocusItem(), expected);
        QVERIFY(controller->keyboardEngaged());
        // A 1 is the start of the 12.
        QTest::keyClick(view, Qt::Key_1);
        QCOMPARE(controller->digitBuffer(), QStringLiteral("1"));
    }

    void tabFromTheStatusBarLeavesOneFullRing()
    {
        MainWindow window(std::make_unique<CannedPuzzleProvider>(grid()));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *selector = onlyChild<QComboBox>(&window);
        QVERIFY(selector);
        QQuickItem *tile = anyFreeTile(tilePool);
        QQuickItem *cell = firstCell(boardView, isCurrent);
        QVERIFY(tile);
        QVERIFY(cell);
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, centreOf(tile));
        QVERIFY2(tile->property("selected").toBool(), "the click must select the tile it was aimed at");
        QObject *cellBorder = borderOf(faceOf(cell));
        QObject *tileBorder = borderOf(faceOf(tile));
        QVERIFY(cellBorder);
        QVERIFY(tileBorder);
        QCOMPARE(tileBorder->property("color").value<QColor>().alpha(), 255);
        QCOMPARE(cellBorder->property("width").toReal(), 1.0);

        QVERIFY(tabFromTheStatusBarInto(selector, view));
        QTRY_COMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QVERIFY(tile->property("selected").toBool());
        QVERIFY(cellBorder->property("width").toReal() >= 2.0);
        QCOMPARE(cellBorder->property("color").value<QColor>().alpha(), 255);
        QCOMPARE(tileBorder->property("color").value<QColor>().alpha(), 102);
    }

    // Shift+Tab lands on the board too while the pool cannot take the focus, even if it was left there.
    void aTabEntryWhilePausedWaitsForTheResume_data()
    {
        QTest::addColumn<bool>("leftInThePool");
        QTest::addColumn<int>("modifiers");
        QTest::newRow("tab") << false << static_cast<int>(Qt::NoModifier);
        QTest::newRow("backtab after the pool") << true << static_cast<int>(Qt::ShiftModifier);
    }
    void aTabEntryWhilePausedWaitsForTheResume()
    {
        QFETCH(bool, leftInThePool);
        QFETCH(int, modifiers);
        MainWindow window(std::make_unique<CannedPuzzleProvider>(grid()));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        auto *selector = onlyChild<QComboBox>(&window);
        QVERIFY(controller);
        QVERIFY(selector);
        QAction *pause = window.actionCollection()->action(QStringLiteral("game_pause"));
        QVERIFY(pause);
        if (leftInThePool) {
            view->setFocus();
            QTest::keyClick(view, Qt::Key_Tab);
            QCOMPARE(controller->focusArea(), BoardController::FocusArea::Pool);
        }
        pause->trigger();
        QCOMPARE(session->state(), GameSession::State::Paused);

        QVERIFY(tabFromTheStatusBarInto(selector, view, Qt::KeyboardModifiers(modifiers)));
        // The deferred hand-over runs while paused and engages the keyboard.
        QTRY_COMPARE(controller->focusArea(), BoardController::FocusArea::Board);
        QTRY_VERIFY(controller->keyboardEngaged());
        QTest::keyClick(view, Qt::Key_1);
        QCOMPARE(controller->digitBuffer(), QString());

        pause->trigger();
        QCOMPARE(session->state(), GameSession::State::Running);
        QTRY_COMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QCOMPARE(controller->focusArea(), BoardController::FocusArea::Board);
        QTest::keyClick(view, Qt::Key_1);
        QCOMPARE(controller->digitBuffer(), QStringLiteral("1"));
    }

    void aTabEntryWhileGeneratingWaitsForThePuzzle()
    {
        auto canned = std::make_unique<CannedPuzzleProvider>(grid());
        CannedPuzzleProvider &provider = *canned;
        MainWindow window(std::move(canned));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        auto *selector = onlyChild<QComboBox>(&window);
        QVERIFY(controller);
        QVERIFY(selector);
        provider.setHold(true);
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Generating);

        QVERIFY(tabFromTheStatusBarInto(selector, view));
        QTRY_COMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QTest::keyClick(view, Qt::Key_1);
        QCOMPARE(controller->digitBuffer(), QString());

        QVERIFY(provider.release());
        QCOMPARE(session->state(), GameSession::State::Running);
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);
        QTest::keyClick(view, Qt::Key_1);
        QCOMPARE(controller->digitBuffer(), QStringLiteral("1"));
    }

    // Only Tab hands the keyboard on; a click means the pointer is in use.
    void aClickFromTheStatusBarIsNotTakenForTheKeyboard()
    {
        MainWindow window(std::make_unique<CannedPuzzleProvider>(grid()));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        auto *selector = onlyChild<QComboBox>(&window);
        QVERIFY(controller);
        QVERIFY(selector);
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Down);
        QVERIFY(controller->keyboardEngaged());

        selector->setFocus(Qt::MouseFocusReason);
        QQuickItem *blank = firstCell(boardView, isBlank);
        QVERIFY(blank);
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, centreOf(blank));
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(view));
        QCOMPARE(view->quickWindow()->activeFocusItem(), boardView);
        // Let anything deferred run.
        QTest::qWait(50);
        QVERIFY2(!controller->keyboardEngaged(), "a click is pointer use");

        QTest::keyClick(view, Qt::Key_Down);
        QVERIFY(controller->keyboardEngaged());
        QQuickItem *tile = anyFreeTile(tilePool);
        QVERIFY(tile);
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, centreOf(tile));
        QTRY_VERIFY2(!controller->keyboardEngaged(), "a click on a tile is pointer use too");
    }

    void hoveringABlankCellDrawsTheHoverBorder()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        const QColor hover = theme->hoverColor();
        QVERIFY(hover.isValid());
        const auto awayAfterwards = qScopeGuard([view] {
            QTest::mouseMove(view, QPoint(1, 1));
        });
        QQuickItem *blank = firstCell(boardView, isUnfocusedBlank);
        QVERIFY(blank);
        QObject *border = borderOf(faceOf(blank));
        QVERIFY(border);
        QCOMPARE(border->property("width").toReal(), 0.0);

        QTest::mouseMove(view, centreOf(blank));
        QTRY_COMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(border->property("color").value<QColor>(), hover);
    }

    void aHoveredFocusedCellKeepsItsFocusRing()
    {
        // The board's window is never active, but it is drawn as if it were.
        QPalette pal = QApplication::palette();
        pal.setColor(QPalette::Inactive, QPalette::Highlight, Qt::magenta);
        QApplication::setPalette(pal);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        QVERIFY(theme->hoverColor().isValid());
        const auto awayAfterwards = qScopeGuard([view] {
            QTest::mouseMove(view, QPoint(1, 1));
        });
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Escape); // engages the keyboard without moving the cursor
        QQuickItem *current = firstCell(boardView, isCurrent);
        QVERIFY(current);
        QObject *border = borderOf(faceOf(current));
        QVERIFY(border);
        QVERIFY(border->property("width").toReal() >= 2.0);

        QTest::mouseMove(view, centreOf(current));
        QTRY_VERIFY(mouseAreaOf(current)->property("containsMouse").toBool());
        QVERIFY(border->property("width").toReal() >= 2.0);
        QCOMPARE(border->property("color").value<QColor>(), QApplication::palette().color(QPalette::Highlight));
    }

    void aGivenCellNeverShowsTheHoverBorder()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        QVERIFY(theme->hoverColor().isValid());
        const auto awayAfterwards = qScopeGuard([view] {
            QTest::mouseMove(view, QPoint(1, 1));
        });
        QQuickItem *blank = firstCell(boardView, isUnfocusedBlank);
        QQuickItem *given = firstCell(boardView, isGiven);
        QVERIFY(blank);
        QVERIFY(given);
        QObject *blankArea = mouseAreaOf(blank);
        QVERIFY(blankArea);
        // First over a blank, to show hovering works here at all.
        QTest::mouseMove(view, centreOf(blank));
        QTRY_VERIFY(blankArea->property("containsMouse").toBool());

        QTest::mouseMove(view, centreOf(given));
        QTRY_VERIFY(!blankArea->property("containsMouse").toBool());
        QVERIFY(!mouseAreaOf(given)->property("containsMouse").toBool());
        QCOMPARE(borderOf(faceOf(given))->property("width").toReal(), 0.0);
    }

    void hoveringAFreeTileDrawsTheHoverBorder()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        const QColor hover = theme->hoverColor();
        QVERIFY(hover.isValid());
        const auto awayAfterwards = qScopeGuard([view] {
            QTest::mouseMove(view, QPoint(1, 1));
        });
        QQuickItem *tile = anyFreeTile(tilePool);
        QVERIFY(tile);
        QObject *border = borderOf(faceOf(tile));
        QVERIFY(border);
        QCOMPARE(border->property("width").toReal(), 0.0);

        QTest::mouseMove(view, centreOf(tile));
        QTRY_COMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(border->property("color").value<QColor>(), hover);
    }

    // An announcement, since the AT-SPI bridge drops Alert events.
    void pausingAnnouncesTheCover()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(view);
        QQuickItem *cover = coverOf(view->rootObject());
        QVERIFY(cover);
        announcements().clear();
        m_previousUpdateHandler = QAccessible::installUpdateHandler(recordAnnouncements);
        m_updateHandlerReplaced = true;

        session->togglePause();
        QCOMPARE(session->state(), GameSession::State::Paused);
        QTRY_COMPARE(announcements().size(), 1);
        QCOMPARE(announcements().first().first, cover);
        QCOMPARE(announcements().first().second, QStringLiteral("The board is hidden while the game is paused."));
    }

    // A new game while paused keeps the cover up; only what it says changes.
    void aNewGameWhilePausedAnnouncesTheNewCover()
    {
        auto canned = std::make_unique<CannedPuzzleProvider>(grid());
        CannedPuzzleProvider &provider = *canned;
        MainWindow window(std::move(canned));
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        QQuickItem *cover = coverOf(view->rootObject());
        QVERIFY(cover);
        session->togglePause();
        QCOMPARE(session->state(), GameSession::State::Paused);
        announcements().clear();
        m_previousUpdateHandler = QAccessible::installUpdateHandler(recordAnnouncements);
        m_updateHandlerReplaced = true;

        provider.setHold(true);
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Generating);
        QTRY_COMPARE(announcements().size(), 1);
        QCOMPARE(announcements().first().first, cover);
        QCOMPARE(announcements().first().second, QStringLiteral("The board is hidden while a new puzzle is being generated."));
        QVERIFY(provider.release());
    }

    void aFullBoardWithMistakesIsAnnounced()
    {
        AppWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *notice = onlyChild<KMessageWidget>(&window);
        QVERIFY(notice);
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QVERIFY(putTheKnownPuzzleOnTheBoard(session));
        announcements().clear();
        m_previousUpdateHandler = QAccessible::installUpdateHandler(recordAnnouncements);
        m_updateHandlerReplaced = true;

        QVERIFY(fillWrongly(session));
        QTRY_VERIFY(announcements().contains(std::pair<QObject *, QString>(notice, notice->text())));
    }

    // The session must die before what it borrows, so it cannot be a QObject child.
    void theWindowOwnsTheSessionOutsideTheChildTree()
    {
        AppWindow window;
        QCOMPARE(window.findChildren<GameSession *>().size(), 0);
        GameSession *session = sessionOf(window);
        QVERIFY(session);
        QCOMPARE(session->parent(), nullptr);
    }

    void theWindowSurvivesRepeatedConstructionAndDestruction()
    {
        for (int round = 0; round < 3; ++round) {
            AppWindow window;
            QVERIFY(showBoard(window));
        }
    }

    // Quit with the event loop running, so the deferred delete actually runs.
    void quitActionDeletesTheWindowThroughTheEventLoop()
    {
        // Closing the last window would quit the event loop; restored by a guard.
        const bool quitOnLast = QApplication::quitOnLastWindowClosed();
        const auto restoreQuitOnLast = qScopeGuard([quitOnLast] {
            QApplication::setQuitOnLastWindowClosed(quitOnLast);
        });
        QApplication::setQuitOnLastWindowClosed(false);

        auto *window = new AppWindow;
        window->show();
        QPointer<MainWindow> guard(window);
        // Do not leave a live window behind if the slot fails early.
        const auto closeIfItSurvives = qScopeGuard([&guard] {
            if (guard) {
                guard->close();
                delete guard;
            }
        });
        QVERIFY(runningSession(*window));
        QAction *quit = window->actionCollection()->action(QStringLiteral("game_quit"));
        QVERIFY(quit);
        quit->trigger();
        // QTRY_VERIFY runs the event loop, so the deferred delete happens.
        QTRY_VERIFY(guard.isNull());
    }

    // A misnamed action silently drops out of the menus.
    void everyActionTheLayoutAsksForExists()
    {
        AppWindow window;
        const QStringList names{
            QStringLiteral("game_new"),
            QStringLiteral("game_restart"),
            QStringLiteral("game_pause"),
            QStringLiteral("move_hint"),
            QStringLiteral("game_highscores"),
            QStringLiteral("game_quit"),
            QStringLiteral("options_configure"),
        };
        for (const QString &name : names) {
            QVERIFY2(window.actionCollection()->action(name), qPrintable(name));
        }
    }

    // ui_standards.rc already lists move_hint in the Move menu.
    void theHintActionAppearsInExactlyOneMenu()
    {
        AppWindow window;
        QAction *hint = window.actionCollection()->action(QStringLiteral("move_hint"));
        QVERIFY(hint);
        int menus = 0;
        const QList<QMenu *> found = window.menuBar()->findChildren<QMenu *>();
        for (QMenu *menu : found) {
            menus += menu->actions().contains(hint) ? 1 : 0;
        }
        QCOMPARE(menus, 1);
    }

    // The standard toolbar has actions this game lacks, so this also shows our file was read.
    void theToolBarCarriesTheGamesOwnActions()
    {
        AppWindow window;
        auto *bar = window.findChild<QToolBar *>(QStringLiteral("mainToolBar"));
        QVERIFY(bar);
        QStringList names;
        const QList<QAction *> actions = bar->actions();
        for (QAction *action : actions) {
            if (!action->isSeparator()) {
                names.append(action->objectName());
            }
        }
        // Order matters.
        QCOMPARE(names, QStringList({QStringLiteral("game_new"), QStringLiteral("game_restart"), QStringLiteral("game_pause"), QStringLiteral("move_hint")}));
    }

    void theDifficultySelectorStartsOnEasyWithAllLevels()
    {
        AppWindow first;
        AppWindow second; // must not add the levels again
        KGameDifficulty *difficulty = KGameDifficulty::global();
        QCOMPARE(difficulty->levels().size(), 4);
        QVERIFY(difficulty->currentLevel());
        QCOMPARE(difficulty->currentLevel()->standardLevel(), KGameDifficultyLevel::Easy);
        QCOMPARE(difficultyFor(difficulty->currentLevel()->standardLevel()), Difficulty::Easy);
    }

    void theStatusBarShowsTheClockAndOnlyThenThePenalty()
    {
        AppWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        GameSession *session = runningSession(window);
        QVERIFY(session);
        const QList<QLabel *> labels = window.statusBar()->findChildren<QLabel *>();
        // Only the clock and the penalty.
        QCOMPARE(labels.size(), 2);

        auto shown = [&labels] {
            QStringList texts;
            for (QLabel *label : labels) {
                if (label->isVisible() && !label->text().isEmpty()) {
                    texts.append(label->text());
                }
            }
            return texts.join(QLatin1Char(' '));
        };
        auto onShow = [&labels] {
            int count = 0;
            for (QLabel *label : labels) {
                count += label->isVisible() ? 1 : 0;
            }
            return count;
        };
        // The label is written on the tick, before this spy sees it.
        QSignalSpy clockTicked(session, &GameSession::elapsedSecondsChanged);
        // Wait until the clock has moved: "0:00" would also match a frozen clock.
        QTRY_VERIFY_WITH_TIMEOUT(session->elapsedSeconds() >= 1, 5000);
        QVERIFY(clockTicked.wait(2000));
        QVERIFY(shown().contains(formatDuration(session->elapsedSeconds())));
        QVERIFY(!shown().contains(penaltyText(15)));
        // Hidden, not just empty.
        QCOMPARE(onShow(), 1);

        QLabel *clock = nullptr;
        QLabel *penalty = nullptr;
        for (QLabel *label : labels) {
            (label->isVisible() ? clock : penalty) = label;
        }
        QVERIFY(clock && penalty);
        // Permanent widgets lay out on a posted LayoutRequest.
        auto settle = [&window] {
            QApplication::sendPostedEvents(window.statusBar(), QEvent::LayoutRequest);
            window.statusBar()->layout()->activate();
        };
        settle();
        const int clockXBefore = clock->x();

        const QList<int> blanks = session->position().blankCells();
        QVERIFY(!blanks.isEmpty());
        QVERIFY(session->hint(blanks.first())); // +15 s
        QCOMPARE(session->penaltySeconds(), 15);
        // Right away: the next tick would repaint the bar.
        QVERIFY(shown().contains(penaltyText(15)));
        QCOMPARE(onShow(), 2);

        // The clock stays outermost, so it does not move when the penalty grows.
        settle();
        QCOMPARE(clock->x(), clockXBefore);
        QVERIFY2(clock->x() > penalty->x(), "the clock must sit outermost");
    }

    // Each action is checked both off and on.
    void theActionsFollowWhatTheGameCanDo()
    {
        AppWindow window;
        QAction *pause = window.actionCollection()->action(QStringLiteral("game_pause"));
        QAction *hint = window.actionCollection()->action(QStringLiteral("move_hint"));
        QAction *restart = window.actionCollection()->action(QStringLiteral("game_restart"));
        QVERIFY(pause && hint && restart);
        // Still generating: nothing to pause, hint at or replay.
        QCOMPARE(pause->isEnabled(), false);
        QCOMPARE(hint->isEnabled(), false);
        QCOMPARE(restart->isEnabled(), false);

        GameSession *session = runningSession(window);
        QVERIFY(session);
        QCOMPARE(pause->isEnabled(), true);
        QCOMPARE(hint->isEnabled(), true);
        QCOMPARE(restart->isEnabled(), true);
        QCOMPARE(pause->isChecked(), false);

        pause->trigger();
        QCOMPARE(session->state(), GameSession::State::Paused);
        QCOMPARE(pause->isChecked(), true);
        QCOMPARE(hint->isEnabled(), false);
        QCOMPARE(pause->isEnabled(), true);
        QCOMPARE(restart->isEnabled(), true);

        pause->trigger();
        QCOMPARE(session->state(), GameSession::State::Running);
        QCOMPARE(pause->isChecked(), false);
        QCOMPARE(hint->isEnabled(), true);

        // Paused from elsewhere, so the action must follow on its own.
        session->togglePause();
        QCOMPARE(session->state(), GameSession::State::Paused);
        QCOMPARE(pause->isChecked(), true);
        session->togglePause();
        QCOMPARE(pause->isChecked(), false);
    }

    void theSettingsPageBindsTheOptionAndSaysItOnce()
    {
        AppWindow window;
        QAction *configure = window.actionCollection()->action(QStringLiteral("options_configure"));
        QVERIFY(configure);
        configure->trigger();

        auto *check = window.findChild<QCheckBox *>(QStringLiteral("kcfg_ErrorCheck"));
        // KConfigXT binds by the kcfg_ name.
        QVERIFY2(check, "the option must be bound to the ErrorCheck entry by name");
        QCOMPARE(check->text(), QStringLiteral("Highlight wrong tiles"));
        QCOMPARE(check->whatsThis(), QStringLiteral("Highlight wrong tiles as soon as they are placed."));
    }

    void restartingReplaysThePuzzleFromZero()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QAction *restart = window.actionCollection()->action(QStringLiteral("game_restart"));
        QVERIFY(restart);
        QVERIFY(restart->isEnabled());

        const QList<int> blanks = session->position().blankCells();
        QVERIFY(session->hint(blanks.first()));
        QCOMPARE(session->hintsUsed(), 1);

        restart->trigger();
        QCOMPARE(session->state(), GameSession::State::Running);
        QVERIFY(!session->scoreEligible());
        QCOMPARE(session->hintsUsed(), 0);
        QVERIFY(session->position().isEmpty(blanks.first()));
    }

    void theWindowSizesTheBoardView()
    {
        AppWindow window;
        auto *view = onlyChild<QQuickWidget>(&window);
        QVERIFY(view);
        QCOMPARE(view->resizeMode(), QQuickWidget::SizeRootObjectToView);
        QCOMPARE(view->minimumSize(), QSize(480, 520));
    }
    void theBoardFollowsAFontChange()
    {
        const QFont original = QApplication::font();
        const auto restore = qScopeGuard([original] {
            QApplication::setFont(original);
        });
        AppWindow window;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        QFont larger = original;
        larger.setPointSize(30);
        QApplication::setFont(larger);
        QTRY_VERIFY2(theme->fontScale() > 1.0, "30 pt is larger than the 10 pt default");
    }

    void theFallbackFaceIsAShadeOfTheBackground()
    {
        const QPalette pal = collidingPalette();
        QApplication::setPalette(pal);
        AppWindow window;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        const QColor background = pal.color(QPalette::Window);
        const QColor lifted = KColorScheme::shade(background, KColorScheme::MidlightShade);
        QVERIFY(lifted != background);
        QCOMPARE(theme->tileColor(), lifted);
        QCOMPARE(theme->givenColor(), lifted);
        QCOMPARE(theme->cellColor(), lifted);
    }
    void theSettingsBelongToTheWindow()
    {
        AppWindow window;
        QVERIFY(onlyChild<KCoreConfigSkeleton>(&window));
    }

    void winningStoresTheScoreAndThenReportsIt()
    {
        AppWindow window;
        auto *controller = onlyChild<BoardController>(&window);
        QVERIFY(controller);
        GameSession *session = runningSession(window);
        QVERIFY(session);
        // The win must bring the keyboard back from the pool.
        controller->setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(controller->focusArea(), BoardController::FocusArea::Pool);

        ModalCloser closer;
        solveWithHints(session);
        QCOMPARE(session->state(), GameSession::State::Won);
        // won() is emitted inside hint(); the dialog must come later.
        QVERIFY2(closer.titles().isEmpty(), "the result must open after the winning move");

        QTRY_VERIFY(closer.titles().contains(QStringLiteral("Puzzle Solved")));
        // Only the result: the score is saved without asking.
        QCOMPARE(closer.titles(), QStringList{QStringLiteral("Puzzle Solved")});
        QCOMPARE(controller->focusArea(), BoardController::FocusArea::Board);
        QVERIFY2(!KGameDifficulty::global()->isGameRunning(), "a solved puzzle is not a game in progress");
        QCOMPARE(session->state(), GameSession::State::Won);

        const int score = Scoring::score(session->elapsedSeconds(), session->hintsUsed(), session->errorsMade());
        // Also proves the name was filled in: without one nothing is written.
        QCOMPARE(highScoreInTheTable(&window), score);

        QVERIFY(!closer.bodies().isEmpty());
        const QString body = closer.bodies().constFirst();
        const QString expected = resultText(session->elapsedSeconds(), session->hintsUsed(), session->errorsMade(), score, true, 1);
        QVERIFY2(body.contains(expected), qPrintable(QStringLiteral("expected:\n") + expected + QStringLiteral("\nshown:\n") + body));

        // The table shown is the one written.
        window.actionCollection()->action(QStringLiteral("game_highscores"))->trigger();
        QCOMPARE(closer.titles(), QStringList({QStringLiteral("Puzzle Solved"), QStringLiteral("High Scores")}));
        const QString shown = closer.bodies().constLast();
        // A score of 45 is shown as "0:45".
        QVERIFY2(shown.contains(formatDuration(score)), qPrintable(shown));
        QVERIFY2(!shown.contains(QStringLiteral("#1\n-\n-\n-")), qPrintable(shown));
    }

    void aReplayedPuzzleNeverReachesTheTable()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        window.actionCollection()->action(QStringLiteral("game_restart"))->trigger();
        QVERIFY(!session->scoreEligible());

        ModalCloser closer;
        solveWithHints(session);
        QCOMPARE(session->state(), GameSession::State::Won);
        QTRY_VERIFY(closer.titles().contains(QStringLiteral("Puzzle Solved")));

        QCOMPARE(highScoreInTheTable(&window), 0);
        // And the player is told.
        const QString body = closer.bodies().constFirst();
        QVERIFY2(body.contains(QStringLiteral("This game does not enter the high score table.")), qPrintable(body));
    }

    void restartingAWonGameMarksAGameRunningAgain()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        ModalCloser closer;
        solveWithHints(session);
        QTRY_VERIFY(closer.titles().contains(QStringLiteral("Puzzle Solved")));
        QVERIFY(!KGameDifficulty::global()->isGameRunning());

        window.actionCollection()->action(QStringLiteral("game_restart"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Running);
        QVERIFY2(KGameDifficulty::global()->isGameRunning(), "a replayed puzzle is a game in progress");
    }

    // Other slots close the result; here its two buttons are pressed.
    void winningAndAskingForANewGameStartsOne()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        const Puzzle wonPuzzle = session->position().puzzle();

        ModalCloser closer(QStringLiteral("New Game"));
        solveWithHints(session);
        QCOMPARE(session->state(), GameSession::State::Won);
        // pressed(), since titles() also lists dialogs that were only closed.
        QTRY_COMPARE(closer.pressed(), QStringList{QStringLiteral("Puzzle Solved")});

        QVERIFY2(waitUntilRunning(session), "New Game must start a game");
        // A new puzzle, not just a fresh clock.
        QVERIFY2(session->position().puzzle() != wonPuzzle, "the won puzzle must be gone");
        QVERIFY2(session->scoreEligible(), "a new puzzle can enter the table");
        QVERIFY2(KGameDifficulty::global()->isGameRunning(), "a new game is in progress");
        // The table was not opened as well.
        QCOMPARE(closer.titles(), QStringList{QStringLiteral("Puzzle Solved")});
    }

    void winningAndAskingForTheHighScoresOpensTheTable()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        const Puzzle wonPuzzle = session->position().puzzle();

        ModalCloser closer(QStringLiteral("Show High Scores"));
        solveWithHints(session);
        QCOMPARE(session->state(), GameSession::State::Won);
        QTRY_COMPARE(closer.pressed(), QStringList{QStringLiteral("Puzzle Solved")});
        // The table has no such button, so it is closed rather than answered.
        QTRY_COMPARE(closer.titles(), QStringList({QStringLiteral("Puzzle Solved"), QStringLiteral("High Scores")}));
        // The player's score is in the table that came up, marked as the new entry.
        QVERIFY(closer.boldTexts().contains(formatDuration(Scoring::score(session->elapsedSeconds(), session->hintsUsed(), session->errorsMade()))));

        // Viewing the table does not start a game.
        QCOMPARE(session->state(), GameSession::State::Won);
        QCOMPARE(session->position().puzzle(), wonPuzzle);
        QVERIFY2(!KGameDifficulty::global()->isGameRunning(), "showing the table leaves the finished game finished");
    }

    // Raised directly, since the generator never fails on a valid request.
    void aGenerationThatFailedIsPutToThePlayer()
    {
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);

        ModalCloser closer;
        // KMessageBox::error() runs its own event loop.
        Q_EMIT session->generationFailed();
        QCOMPARE(closer.titles(), QStringList{QStringLiteral("Generation Failed")});
        QVERIFY(!closer.bodies().isEmpty());
        const QString body = closer.bodies().constFirst();
        QVERIFY2(body.contains(QStringLiteral("Could not generate a puzzle. Please try again.")), qPrintable(body));
    }
    void theSessionUsesTheWindowsProvider()
    {
        const auto puzzle = generate(Difficulty::Easy, 1);
        QVERIFY(puzzle.has_value());
        auto canned = std::make_unique<CannedPuzzleProvider>(*puzzle);
        CannedPuzzleProvider &provider = *canned;
        provider.setFailNextRequest(true);

        ModalCloser closer;
        MainWindow window(std::move(canned));
        QCOMPARE(closer.titles(), QStringList{QStringLiteral("Generation Failed")});
    }
    void aFailedNewGameLeavesAnEmptyBoard()
    {
        const auto puzzle = generate(Difficulty::Easy, 1);
        QVERIFY(puzzle.has_value());
        auto canned = std::make_unique<CannedPuzzleProvider>(*puzzle);
        CannedPuzzleProvider &provider = *canned;
        MainWindow window(std::move(canned));
        GameSession *session = sessionOf(window);
        QVERIFY(session);
        QCOMPARE(session->state(), GameSession::State::Running);
        QCOMPARE(session->position().cellCount(), 25);

        provider.setHold(true);
        ModalCloser closer;
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Generating);
        QVERIFY(provider.releaseFailure());
        QCOMPARE(session->state(), GameSession::State::Idle);
        QCOMPARE(session->position().cellCount(), 0);
        QCOMPARE(closer.titles(), QStringList{QStringLiteral("Generation Failed")});
        QVERIFY(window.actionCollection()->action(QStringLiteral("game_new"))->isEnabled());
        QVERIFY(!window.actionCollection()->action(QStringLiteral("game_restart"))->isEnabled());
        QVERIFY2(!KGameDifficulty::global()->isGameRunning(), "no game is in progress");
    }
    void changingTheLevelDuringAGameIsConfirmedFirst()
    {
        KGameDifficulty *difficulty = KGameDifficulty::global();
        // Declared before the window, so it runs after the window is gone.
        const auto restoreLevel = levelRestorer();
        AppWindow window;
        QVERIFY(runningSession(window));
        QVERIFY2(difficulty->isGameRunning(), "starting a game must mark it running");

        const KGameDifficultyLevel *hard = nullptr;
        const QList<const KGameDifficultyLevel *> levels = difficulty->levels();
        for (const KGameDifficultyLevel *level : levels) {
            if (level->standardLevel() == KGameDifficultyLevel::Hard) {
                hard = level;
            }
        }
        QVERIFY(hard);
        ModalCloser closer;
        // select() runs the confirmation inline.
        difficulty->select(hard);
        QCOMPARE(closer.titles().size(), 1);
        // Closed, not confirmed: nothing changed.
        QCOMPARE(difficulty->currentLevel()->standardLevel(), KGameDifficultyLevel::Easy);
    }

    void aFullButWrongBoardIsAnnouncedWhateverTheHighlighting()
    {
        AppWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *notice = onlyChild<KMessageWidget>(&window);
        QVERIFY(notice);
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QVERIFY(!notice->isVisible());
        QCOMPARE(notice->messageType(), KMessageWidget::Warning);
        QVERIFY(!notice->isCloseButtonVisible());
        QCOMPARE(notice->text(), QStringLiteral("The board is full, but some tiles are wrong."));
        QVERIFY(putTheKnownPuzzleOnTheBoard(session));

        QVERIFY(setErrorCheck(window, false));
        QVERIFY2(fillWrongly(session), "the board must be full and wrong");
        QCOMPARE(session->state(), GameSession::State::Running);
        QTRY_VERIFY(notice->isVisible());
        const QList<int> blanks = session->position().blankCells();
        const auto marked = [session, &blanks] {
            return std::ranges::any_of(blanks, [session](int cell) {
                return session->position().hasError(cell);
            });
        };
        QVERIFY(!marked());
        // The setting applies to the game in progress.
        QVERIFY(setErrorCheck(window, true));
        QVERIFY(marked());
        QVERIFY(notice->isVisible());
        QVERIFY(setErrorCheck(window, false));
        QVERIFY(!marked());

        const int cell = blanks.first();
        const Tile tile = session->position().placedAt(cell)->tile;
        session->clearCell(cell);
        QTRY_VERIFY(!notice->isVisible());
        QVERIFY(setErrorCheck(window, true));
        session->place(cell, session->position().findFree(tile));
        QTRY_VERIFY(notice->isVisible());
    }

    void startingOverDropsTheSaveAndTheNotice()
    {
        AppWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *notice = onlyChild<KMessageWidget>(&window);
        QVERIFY(notice);
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QVERIFY(putTheKnownPuzzleOnTheBoard(session));
        QVERIFY(setErrorCheck(window, false));
        SessionStore store(KSharedConfig::openStateConfig());

        // restart() replays the same puzzle, so both halves use it.
        QVERIFY(fillWrongly(session));
        QTRY_VERIFY(notice->isVisible());
        store.save(session->captureState());
        QVERIFY(store.load().has_value());
        window.actionCollection()->action(QStringLiteral("game_restart"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Running);
        QVERIFY(!store.load().has_value());
        QTRY_VERIFY(!notice->isVisible());

        QVERIFY(fillWrongly(session));
        QTRY_VERIFY(notice->isVisible());
        store.save(session->captureState());
        QVERIFY(store.load().has_value());
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        // Generation runs on a thread, so the board has not reset yet.
        QCOMPARE(session->state(), GameSession::State::Generating);
        // animatedHide() hides at once or animates, depending on the style.
        QVERIFY2(!notice->isVisible() || notice->isHideAnimationRunning(), "the notice must go as soon as a new game is asked for");
        QVERIFY2(!store.load().has_value(), "the save must go too");
    }

    // A game in progress is state, not a setting.
    void theSaveGoesToTheStateFile()
    {
        KSharedConfig::Ptr settingsFile = KSharedConfig::openConfig();
        settingsFile->deleteGroup(QStringLiteral("Session"));
        settingsFile->sync();
        {
            AppWindow window;
            QVERIFY(runningSession(window));
            sendCloseEvent(window);
        }
        QVERIFY2(KSharedConfig::openStateConfig()->group(QStringLiteral("Session")).exists(), "a game closed while running is kept in the state file");
        QVERIFY2(!KSharedConfig::openConfig()->group(QStringLiteral("Session")).exists(), "the settings file keeps no save");
    }

    void closingKeepsOnlyTheGameInPlay()
    {
        SessionStore store(KSharedConfig::openStateConfig());
        const auto puzzle = generate(Difficulty::Easy, 4242);
        QVERIFY(puzzle);
        SessionState saved = saveOf(*puzzle);
        saved.elapsedSeconds = 61;
        saved.hints = 2;
        store.save(saved);

        AppWindow window;
        GameSession *session = sessionOf(window);
        QVERIFY(session);
        // Back at once, with nothing to generate.
        QCOMPARE(session->state(), GameSession::State::Running);
        QCOMPARE(session->position().puzzle(), *puzzle);
        QCOMPARE(session->hintsUsed(), 2);

        const QList<int> blanks = session->position().blankCells();
        QVERIFY(!blanks.isEmpty());
        QVERIFY(session->hint(blanks.first()));
        sendCloseEvent(window);
        const auto kept = store.load();
        QVERIFY2(kept.has_value(), "an unfinished game must be kept");
        QCOMPARE(kept->puzzle, *puzzle);
        QCOMPARE(kept->hints, 3);
        QCOMPARE(kept->placements.size(), 1);
        QVERIFY(kept->elapsedSeconds >= 61);

        // A solved game must not be written back.
        ModalCloser closer;
        solveWithHints(session);
        QTRY_VERIFY(closer.titles().contains(QStringLiteral("Puzzle Solved")));
        QVERIFY2(!store.load().has_value(), "a solved game must not be kept");
        sendCloseEvent(window);
        QVERIFY2(!store.load().has_value(), "closing must not write it back");

        // Closing while a new puzzle is being generated must not bring back the old game.
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        QVERIFY(runningSession(window));
        sendCloseEvent(window);
        QVERIFY(store.load().has_value());
        window.actionCollection()->action(QStringLiteral("game_new"))->trigger();
        QCOMPARE(session->state(), GameSession::State::Generating);
        sendCloseEvent(window);
        QVERIFY2(!store.load().has_value(), "a game being replaced must not be kept");
    }

    void aWindowThatGoesLeavesNoGameMarkedRunning()
    {
        KGameDifficulty *difficulty = KGameDifficulty::global();
        difficulty->setGameRunning(false);
        {
            AppWindow window;
            QVERIFY(runningSession(window));
            QVERIFY(difficulty->isGameRunning());
        }
        QVERIFY2(!difficulty->isGameRunning(), "the mark outlived the window that set it");
    }

    void anUnfinishedGameIsKeptAndResumed()
    {
        KGameDifficulty *difficulty = KGameDifficulty::global();
        const auto restoreLevel = levelRestorer();
        const auto puzzle = generate(Difficulty::Medium, 12345);
        QVERIFY(puzzle);
        SessionState saved = saveOf(*puzzle);
        saved.elapsedSeconds = 93;
        saved.hints = 1;
        SessionStore(KSharedConfig::openStateConfig()).save(saved);
        // select() would ask for confirmation with nobody to answer.
        difficulty->setGameRunning(true);

        ModalCloser closer;
        AppWindow window;
        QVERIFY2(closer.titles().isEmpty(), "resuming must ask nothing");
        GameSession *session = sessionOf(window);
        QVERIFY(session);
        QCOMPARE(session->state(), GameSession::State::Running);
        QCOMPARE(session->position().puzzle().difficulty, Difficulty::Medium);
        QCOMPARE(session->hintsUsed(), 1);
        QVERIFY(session->elapsedSeconds() >= 93);
        QCOMPARE(difficulty->currentLevel()->standardLevel(), KGameDifficultyLevel::Medium);
        QVERIFY2(difficulty->isGameRunning(), "a resumed game is a game in progress");
        QCOMPARE(session->position().puzzle(), *puzzle);
    }

    void aSaveWithABrokenPuzzleIsDropped()
    {
        const auto restoreLevel = levelRestorer();
        SessionStore store(KSharedConfig::openStateConfig());
        const auto puzzle = generate(Difficulty::Easy, 4242);
        QVERIFY(puzzle);
        SessionState saved = saveOf(*puzzle);
        // The first equation no longer adds up.
        std::get<NumberCell>(saved.puzzle.grid[saved.puzzle.equations.first().result()]).value += 1;
        saved.elapsedSeconds = 61;
        saved.hints = 2;
        store.save(saved);

        QTest::ignoreMessage(QtWarningMsg, "Refusing a saved game: its puzzle is not valid");
        AppWindow window;
        GameSession *session = runningSession(window);
        QVERIFY(session);
        QVERIFY2(session->position().puzzle() != saved.puzzle, "a new puzzle must be generated");
        QCOMPARE(session->hintsUsed(), 0);
        QVERIFY2(session->elapsedSeconds() < 61, "the refused save's clock must not run");
        const QList<int> blanks = session->position().blankCells();
        QVERIFY(!blanks.isEmpty());
        QVERIFY2(session->position().isEmpty(blanks.first()), "nothing of a refused save may reach the board");
        QVERIFY2(!store.load().has_value(), "a refused save must be dropped");
    }

    void theBoardFollowsThePlatformsAnimationSetting()
    {
        KConfigGroup kde(KSharedConfig::openConfig(QStringLiteral("kdeglobals")), QStringLiteral("KDE"));
        const auto restore = qScopeGuard([&kde] {
            kde.deleteEntry(QStringLiteral("AnimationDurationFactor"));
            kde.sync();
        });
        kde.writeEntry(QStringLiteral("AnimationDurationFactor"), 0.0);
        kde.sync();
        {
            AppWindow window;
            auto *theme = onlyChild<BoardTheme>(&window);
            QVERIFY(theme);
            QCOMPARE(theme->animationFactor(), 0.0);
        }
        // Read, not hardcoded.
        kde.writeEntry(QStringLiteral("AnimationDurationFactor"), 0.5);
        kde.sync();
        AppWindow window;
        auto *theme = onlyChild<BoardTheme>(&window);
        QVERIFY(theme);
        QCOMPARE(theme->animationFactor(), 0.5);

        // A change while the game is open reaches the board too.
        if (!qEnvironmentVariableIsSet("DBUS_SESSION_BUS_ADDRESS")) {
            QSKIP("Config change notifications need a session bus");
        }
        kde.writeEntry(QStringLiteral("AnimationDurationFactor"), 0.25, KConfig::Notify);
        kde.sync();
        QTRY_COMPARE(theme->animationFactor(), 0.25);
    }

    // The real press, move and release against a real DropArea.
    void draggingATileOntoABlankPlacesIt()
    {
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        auto *controller = onlyChild<BoardController>(&window);
        QVERIFY(controller);

        // Not the focused blank, which already has a faint ring.
        QQuickItem *blank = firstCell(boardView, isUnfocusedBlank);
        QVERIFY(blank);
        QQuickItem *tile = anyFreeTile(tilePool, blank->property("cellKey").toString());
        QVERIFY(tile);
        const int cellIndex = blank->property("index").toInt();
        const int tileIndex = tile->property("index").toInt();
        QVERIFY2(tileIndex != 0, "a lost drag source reads as tile 0");
        QVERIFY(session->position().isEmpty(cellIndex));

        const QPoint from = centreOf(tile);

        // A tap must still select the tile despite the DragHandler.
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, from);
        QCOMPARE(controller->selectedTile(), tileIndex);
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, from); // and again to deselect
        QCOMPARE(controller->selectedTile(), -1);
        // The largest move that is still a tap.
        const int tap = QApplication::startDragDistance() - 1;
        QVERIFY2(tap > 0, "startDragDistance() must be at least 2 to test a small move as a tap");
        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(view, from + QPoint(tap, tap));
        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, from + QPoint(tap, tap));
        QCOMPARE(controller->selectedTile(), tileIndex);
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, from);
        QCOMPARE(controller->selectedTile(), -1);

        // Give the keyboard the ring first; Escape engages it without moving the cursor.
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Escape);
        QVERIFY(controller->keyboardEngaged());

        QObject *blankBorder = borderOf(faceOf(blank));
        QVERIFY(blankBorder);
        QCOMPARE(blankBorder->property("width").toReal(), 0.0); // not the cursor cell
        QCOMPARE(blank->property("dropTarget").toBool(), false);

        QQuickItem *proxy = proxyOf(dragOverlayIn(view->rootObject()), tile);
        QVERIFY(proxy);
        QQuickItem *refusalCue = refusalCueOf(proxy);
        QVERIFY(refusalCue);
        QVERIFY(!proxy->isVisible()); // no drag, no preview
        QVERIFY(!proxy->property("refused").toBool());

        // Three pixels in: this only lands if the hotspot is used.
        const QPoint to = blank->mapToScene(QPointF(3, 3)).toPoint();
        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
        // Several moves; a single jump can be taken for a click.
        QTest::mouseMove(view, from + QPoint(0, 40));
        QTest::mouseMove(view, (from + to) / 2);
        QTest::mouseMove(view, to);
        QVERIFY2(!controller->keyboardEngaged(), "the start of a drag is pointer use");
        QVERIFY(proxy->isVisible());
        QVERIFY(!qFuzzyCompare(proxy->y() + 1, tile->mapToItem(dragOverlayIn(view->rootObject()), QPointF(0, 0)).y() + 1));
        QTRY_VERIFY(blankBorder->property("width").toReal() >= 2.0);
        QCOMPARE(blankBorder->property("color").value<QColor>(), QApplication::palette().color(QPalette::Highlight));
        QVERIFY(blank->property("dropTarget").toBool());
        QVERIFY(!proxy->property("refused").toBool());
        QVERIFY(!refusalCue->property("visible").toBool());
        QVERIFY(proxy->opacity() > 0.8);

        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, to);

        QVERIFY2(!proxy->property("visible").toBool(), "an accepted drop ends the drag rather than animating home");
        QTRY_COMPARE(session->position().placedAt(cellIndex).has_value(), true);
        QCOMPARE(session->position().placedAt(cellIndex)->tileIndex, tileIndex);
        QVERIFY(session->position().isUsed(tileIndex));
        // The highlight goes with the drag; the hairline stays under the pointer.
        QTRY_COMPARE(blankBorder->property("width").toReal(), 1.0);
        QVERIFY(!blank->property("dropTarget").toBool());
        QTRY_VERIFY(!proxy->isVisible());
    }

    void aTileReleasedOnAGivenTravelsBackToItsSlot()
    {
        const auto animations = pinnedAnimationFactor(1.0);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        QQuickItem *overlay = dragOverlayIn(view->rootObject());
        QVERIFY(overlay);
        QQuickItem *tile = anyFreeTile(tilePool);
        QQuickItem *given = firstCell(boardView, isGiven);
        QVERIFY(tile);
        QVERIFY(given);
        QQuickItem *proxy = proxyOf(overlay, tile);
        QVERIFY(proxy);
        QQuickItem *refusalCue = refusalCueOf(proxy);
        QVERIFY(refusalCue);
        // Where the tile is, not the proxy's untouched starting position.
        const QPointF home = tile->mapToItem(overlay, QPointF(0, 0));

        const QPoint from = centreOf(tile);
        const QPoint to = centreOf(given);
        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(view, from + QPoint(0, 40));
        QTest::mouseMove(view, to);
        QVERIFY(proxy->property("refused").toBool());
        QVERIFY(proxy->opacity() < 0.85);
        QVERIFY(refusalCue->property("visible").toBool());
        QVERIFY(!given->property("dropTarget").toBool());
        // One visible codepoint.
        const QString cueText = refusalCue->property("text").toString();
        QCOMPARE(cueText.size(), 1);
        const QChar cueChar = cueText.at(0);
        QVERIFY2(!cueChar.isSpace(), "the cue must not be whitespace");
        // isMark() also rejects enclosing marks.
        QVERIFY2(!cueChar.isMark(), "the cue must not be a combining mark");
        const qreal cueWidth = refusalCue->property("contentWidth").toReal();
        const qreal cueHeight = refusalCue->property("contentHeight").toReal();
        // U+200B passes the checks above but paints nothing.
        QVERIFY2(cueWidth > 0 && cueHeight > 0, qPrintable(QStringLiteral("the refusal glyph painted nothing: %1 x %2").arg(cueWidth).arg(cueHeight)));
        // The proxy does not clip.
        QVERIFY2(cueWidth <= proxy->width() && cueHeight <= proxy->height(), "the refusal glyph must fit the proxy");

        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, to);
        QCOMPARE(session->position().placedAt(given->property("index").toInt()).has_value(), false);
        // Still away the moment the button is released, so this is not a jump.
        QVERIFY2(!qFuzzyCompare(proxy->x() + 1, home.x() + 1) || !qFuzzyCompare(proxy->y() + 1, home.y() + 1), "the proxy must not jump home");
        QTRY_COMPARE(proxy->x(), home.x());
        QTRY_COMPARE(proxy->y(), home.y());
        QTRY_VERIFY(!proxy->isVisible());
        // A refused drag uses nothing and selects nothing.
        QVERIFY(!session->position().isUsed(tile->property("index").toInt()));
    }

    void aSecondDragCancelsAReturnStillInFlight()
    {
        // Slow enough that the return cannot finish on its own.
        const auto animations = pinnedAnimationFactor(10.0);
        AppWindow window;
        const auto shown = showBoard(window);
        QVERIFY(shown);
        const auto [session, view, boardView, tilePool] = *shown;
        QQuickItem *tile = anyFreeTile(tilePool);
        QQuickItem *given = firstCell(boardView, isGiven);
        QVERIFY(tile);
        QVERIFY(given);
        QQuickItem *proxy = proxyOf(dragOverlayIn(view->rootObject()), tile);
        QVERIFY(proxy);
        auto *animation = tile->findChild<QObject *>(QStringLiteral("returnAnimation"));
        QVERIFY(animation);

        const QPoint from = centreOf(tile);
        const QPoint to = centreOf(given);
        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(view, from + QPoint(0, 40));
        QTest::mouseMove(view, to);
        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY2(animation->property("running").toBool(), "the refused proxy must be returning");

        QTest::mousePress(view, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(view, from + QPoint(0, 40));
        QVERIFY2(!animation->property("running").toBool(), "a new drag must cancel the return");
        QTest::mouseRelease(view, Qt::LeftButton, Qt::NoModifier, from + QPoint(0, 40));
    }
};

QTEST_MAIN(MainWindowTest)

#include "mainwindowtest.moc"
