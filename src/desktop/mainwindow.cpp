/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "mainwindow.h"

#include "boardcontroller.h"
#include "boardtheme.h"
#include "difficultymapping.h"
#include "gametext.h"
#include "krossmathsettings.h"
#include <KActionCollection>
#include <KColorScheme>
#include <KConfigDialog>
#include <KConfigGroup>
#include <KGameDifficulty>
#include <KGameHighScoreDialog>
#include <KGameStandardAction>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>
#include <KSharedConfig>
#include <KStandardAction>
#include <KStandardGuiItem>
#include <KToggleAction>
#include <KUser>
#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QEvent>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
// Some schemes paint a face role like the window background; shade it so it stays visible.
QColor faceOver(const QColor &face, const QColor &background)
{
    return face == background ? KColorScheme::shade(background, KColorScheme::MidlightShade) : face;
}
}

// Q_INIT_RESOURCE cannot be used inside a namespace.
static void initKrossMathResources()
{
    Q_INIT_RESOURCE(krossmath);
}

namespace KrossMath
{

MainWindow::MainWindow(std::unique_ptr<PuzzleProvider> provider, QWidget *parent)
    : KXmlGuiWindow(parent)
    , m_provider(std::move(provider))
    , m_settings(new KrossMathSettings)
    , m_session(std::make_unique<GameSession>(m_provider.get(), m_settings))
    , m_theme(new BoardTheme(this))
    , m_controller(new BoardController(this))
    , m_view(new QQuickWidget(this))
    , m_difficulty(KGameDifficulty::global())
    , m_store(KSharedConfig::openStateConfig())
    , m_globalsWatcher(KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kdeglobals"))))
    , m_timeLabel(new QLabel(this))
    , m_penaltyLabel(new QLabel(this))
    , m_mistakesWidget(new KMessageWidget(this))
{
    initKrossMathResources();
    m_settings->setParent(this);
    m_controller->setSession(m_session.get());
    applyPaletteToTheme();
    applyAnimationFactorToTheme();
    applyFontScaleToTheme();
    connect(m_globalsWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group, const QByteArrayList &names) {
        if (group.name() == QLatin1String("KDE") && names.contains("AnimationDurationFactor")) {
            applyAnimationFactorToTheme();
        }
    });

    KLocalization::setupLocalizedContext(m_view->engine());
    m_view->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_view->setMinimumSize(480, 520);
    // Set before loading, which evaluates the bindings right away.
    m_view->setInitialProperties({
        {QStringLiteral("controller"), QVariant::fromValue(m_controller)},
        {QStringLiteral("theme"), QVariant::fromValue(m_theme)},
    });
    m_view->loadFromModule("org.kde.krossmath.board", "BoardScreen");
    // No close button: emptying a cell hides it.
    m_mistakesWidget->setMessageType(KMessageWidget::Warning);
    m_mistakesWidget->setCloseButtonVisible(false);
    m_mistakesWidget->setWordWrap(true);
    m_mistakesWidget->setText(i18nc("@info", "The board is full, but some tiles are wrong."));
    m_mistakesWidget->hide();

    auto *central = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->addWidget(m_mistakesWidget);
    centralLayout->addWidget(m_view);
    setCentralWidget(central);

    setupActions();
    // The one-argument form, so the global singleton is not reparented.
    KGameDifficultyGUI::init(this);
    // Tab and Shift+Tab: the board and the pool are two stops in the window's chain.
    m_view->installEventFilter(this);

    // Clock last, so it does not move when the penalty text changes width.
    statusBar()->addPermanentWidget(m_penaltyLabel);
    statusBar()->addPermanentWidget(m_timeLabel);
    connect(m_session.get(), &GameSession::elapsedSecondsChanged, this, &MainWindow::updateStatusBar);
    connect(m_session.get(), &GameSession::penaltySecondsChanged, this, &MainWindow::updateStatusBar);
    connect(m_session.get(), &GameSession::stateChanged, this, &MainWindow::updateStatusBar);
    connect(m_session.get(), &GameSession::generationFailed, this, [this] {
        m_difficulty->setGameRunning(false);
        KMessageBox::error(this, i18nc("@info", "Could not generate a puzzle. Please try again."), i18nc("@title:window", "Generation Failed"));
    });
    connect(m_session.get(), &GameSession::filledWithMistakes, this, &MainWindow::onFilledWithMistakes);
    connect(m_session.get(), &GameSession::cellOccupancyChanged, this, &MainWindow::onBoardChanged);
    // Queued: won() is emitted from a QML input handler, too early for a modal dialog.
    connect(m_session.get(), &GameSession::won, this, &MainWindow::onWon, Qt::QueuedConnection);

    setupGUI(QSize(640, 720), Default, QStringLiteral("krossmathui.rc"));
    if (const auto saved = m_store.load()) {
        // select() would ask for confirmation while a game is marked running.
        m_difficulty->setGameRunning(false);
        const QList<const KGameDifficultyLevel *> levels = m_difficulty->levels();
        for (const KGameDifficultyLevel *level : levels) {
            if (level->standardLevel() == standardLevelFor(saved->puzzle.difficulty)) {
                m_difficulty->select(level);
            }
        }
        m_difficulty->setGameRunning(true);
        m_session->restoreState(*saved);
    } else {
        newGame();
    }
    // Connected last, so selecting the saved game's level does not start a new game.
    connect(m_difficulty, &KGameDifficulty::currentLevelChanged, this, &MainWindow::onDifficultySelected);
    updateStatusBar();
}

MainWindow::~MainWindow()
{
    // Unhook the controller while the session is still alive.
    m_view->setSource(QUrl());
    m_controller->setSession(nullptr);
    // The singleton outlives this window.
    m_difficulty->setGameRunning(false);
}

void MainWindow::applyPaletteToTheme()
{
    const QPalette pal = palette();
    const KColorScheme view(QPalette::Active, KColorScheme::View);
    const QColor background = pal.color(QPalette::Window);
    m_theme->setCellColor(faceOver(pal.color(QPalette::Base), background));
    m_theme->setGivenColor(faceOver(pal.color(QPalette::AlternateBase), background));
    m_theme->setErrorColor(view.foreground(KColorScheme::NegativeText).color());
    m_theme->setTileColor(faceOver(pal.color(QPalette::Button), background));
    m_theme->setHoverColor(view.decoration(KColorScheme::HoverColor).color());
}

void MainWindow::applyAnimationFactorToTheme()
{
    // The same setting Kirigami uses.
    m_theme->setAnimationFactor(m_globalsWatcher->config()->group(QStringLiteral("KDE")).readEntry("AnimationDurationFactor", 1.0));
}

void MainWindow::applyFontScaleToTheme()
{
    // The board is tuned for 10 pt. height(), since pointSize() is -1 for pixel-sized fonts.
    const QFontMetrics nominal(QFont(font().family(), 10));
    const QFontMetrics actual(font());
    m_theme->setFontScale(nominal.height() > 0 ? static_cast<qreal>(actual.height()) / nominal.height() : 1.0);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view && event->type() == QEvent::FocusIn) {
        m_controller->setViewFocused(true);
        const Qt::FocusReason reason = static_cast<QFocusEvent *>(event)->reason();
        if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason) {
            // Tab enters at the board and Shift+Tab at the pool, once QQuickWidget has handled the focus.
            QTimer::singleShot(0, this, [this, reason] {
                m_controller->noteKeyboardUse();
                m_controller->setFocusArea(BoardController::FocusArea::Board);
                if (reason == Qt::BacktabFocusReason) {
                    m_controller->setFocusArea(BoardController::FocusArea::Pool);
                }
                if (QQuickItem *root = m_view->rootObject()) {
                    QMetaObject::invokeMethod(root, "focusKeyboardArea");
                }
            });
        }
    }
    if (watched == m_view && event->type() == QEvent::FocusOut) {
        const Qt::FocusReason reason = static_cast<QFocusEvent *>(event)->reason();
        // Like a list view: the selection fades and the focus ring goes when the focus moves
        // elsewhere in the window. Switching windows and menu popups do not count.
        if (reason != Qt::ActiveWindowFocusReason && reason != Qt::PopupFocusReason) {
            m_controller->setViewFocused(false);
            m_controller->notePointerUse();
        }
    }
    if (watched == m_view && event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        const bool plain = !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
        if (plain && (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)) {
            // The board and the pool are two stops in the window's chain: Tab goes board, pool, on.
            const bool forward = key->key() == Qt::Key_Tab && !(key->modifiers() & Qt::ShiftModifier);
            const auto target = forward ? BoardController::FocusArea::Pool : BoardController::FocusArea::Board;
            if (m_controller->focusArea() != target) {
                // Send it to the scene so the widget focus chain never sees it.
                QCoreApplication::sendEvent(m_view->quickWindow(), key);
                if (m_controller->focusArea() == target) {
                    return true;
                }
            }
            // From the last stop, or when the pool cannot take the focus.
            focusNextPrevChild(forward);
            return true;
        }
    }
    return KXmlGuiWindow::eventFilter(watched, event);
}

bool MainWindow::event(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange) {
        applyPaletteToTheme();
    }
    if (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange) {
        applyFontScaleToTheme();
    }
    return KXmlGuiWindow::event(event);
}

void MainWindow::setupActions()
{
    KGameStandardAction::gameNew(this, &MainWindow::newGame, actionCollection());
    m_restartAction = KGameStandardAction::restart(this, &MainWindow::restartGame, actionCollection());
    m_pauseAction = KGameStandardAction::pause(this, &MainWindow::togglePause, actionCollection());
    m_hintAction = KGameStandardAction::hint(m_controller, &BoardController::hintCurrentCell, actionCollection());
    KGameStandardAction::highscores(this, &MainWindow::showHighscores, actionCollection());
    KGameStandardAction::quit(this, &MainWindow::close, actionCollection());
    KStandardAction::preferences(this, &MainWindow::showSettings, actionCollection());

    // The singleton keeps its levels across windows.
    if (m_difficulty->levels().isEmpty()) {
        m_difficulty->addStandardLevelRange(KGameDifficultyLevel::Easy, KGameDifficultyLevel::VeryHard, KGameDifficultyLevel::Easy);
    }
}

void MainWindow::newGame()
{
    newGameAt(difficultyFor(KGameDifficulty::globalLevel()));
}

void MainWindow::newGameAt(Difficulty difficulty)
{
    dropSaveAndNotice();
    m_difficulty->setGameRunning(true);
    m_session->newGame(difficulty);
}

void MainWindow::restartGame()
{
    dropSaveAndNotice();
    // Replaying a won puzzle is a running game again.
    if (m_session->state() == GameSession::State::Won) {
        m_difficulty->setGameRunning(true);
    }
    m_session->restart();
}

void MainWindow::dropSaveAndNotice()
{
    m_store.clear();
    m_mistakesWidget->animatedHide();
}

void MainWindow::togglePause(bool paused)
{
    const bool isPaused = m_session->state() == GameSession::State::Paused;
    if (paused != isPaused) {
        m_session->togglePause();
    }
}

void MainWindow::onDifficultySelected(const KGameDifficultyLevel *level)
{
    newGameAt(difficultyFor(level->standardLevel()));
}

void MainWindow::updateStatusBar()
{
    const GameSession::State state = m_session->state();
    m_timeLabel->setText(i18nc("@info:status elapsed play time", "Time: %1", formatDuration(m_session->elapsedSeconds())));
    const QString penalty = penaltyText(m_session->penaltySeconds());
    m_penaltyLabel->setText(penalty);
    m_penaltyLabel->setVisible(!penalty.isEmpty());

    if (m_pauseAction) {
        m_pauseAction->setChecked(state == GameSession::State::Paused);
        m_pauseAction->setEnabled(m_session->inProgress());
    }
    if (m_hintAction) {
        m_hintAction->setEnabled(state == GameSession::State::Running);
    }
    if (m_restartAction) {
        m_restartAction->setEnabled(m_session->canRestart());
    }
}

void MainWindow::onWon(int score)
{
    m_store.clear();
    m_difficulty->setGameRunning(false);
    // The pool cannot be used after a win.
    m_controller->setFocusArea(BoardController::FocusArea::Board);

    int position = 0;
    std::unique_ptr<KGameHighScoreDialog> dialog;
    if (m_session->scoreEligible()) {
        dialog = createHighScoreDialog();
        KGameHighScoreDialog::FieldInfo info;
        info[KGameHighScoreDialog::Score] = QString::number(score);
        info[KGameHighScoreDialog::Time] = formatDuration(score);
        info[KGameHighScoreDialog::Date] = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat);
        // Not AskName: with it, a dismissed dialog would lose the score.
        KUser user;
        QString player = user.property(KUser::FullName).toString();
        if (player.isEmpty()) {
            player = user.loginName();
        }
        info[KGameHighScoreDialog::Name] = player;
        // Lower is better: the score is elapsed seconds plus penalties.
        position = dialog->addScore(info, KGameHighScoreDialog::LessIsMore);
    }

    const KMessageBox::ButtonCode answer = KMessageBox::questionTwoActionsCancel(
        this,
        resultText(m_session->elapsedSeconds(), m_session->hintsUsed(), m_session->errorsMade(), score, m_session->scoreEligible(), position),
        i18nc("@title:window", "Puzzle Solved"),
        KGuiItem(i18nc("@action:button", "New Game"), QStringLiteral("document-new")),
        KGuiItem(i18nc("@action:button", "Show High Scores"), QStringLiteral("games-highscores")),
        KStandardGuiItem::close());
    if (answer == KMessageBox::PrimaryAction) {
        newGame();
    } else if (answer == KMessageBox::SecondaryAction) {
        // The dialog that added the score shows it as the new entry.
        if (dialog) {
            dialog->exec();
        } else {
            showHighscores();
        }
    }
}

void MainWindow::onFilledWithMistakes()
{
    m_mistakesWidget->animatedShow();
    // animatedShow() does not notify screen readers, and the AT-SPI bridge drops Alert events.
    QAccessibleAnnouncementEvent announcement(m_mistakesWidget, m_mistakesWidget->text());
    QAccessible::updateAccessibility(&announcement);
}

void MainWindow::onBoardChanged()
{
    if (!m_session->position().isComplete()) {
        m_mistakesWidget->animatedHide();
    }
}

bool MainWindow::queryClose()
{
    // Never while generating: the save would hold the previous puzzle.
    if (m_session->inProgress()) {
        m_store.save(m_session->captureState());
    }
    return true;
}

void MainWindow::showHighscores()
{
    const auto dialog = createHighScoreDialog();
    dialog->exec();
}

std::unique_ptr<KGameHighScoreDialog> MainWindow::createHighScoreDialog()
{
    // The time column shows the score; the key stays "Time" so saved tables still load.
    auto dialog = std::make_unique<KGameHighScoreDialog>(KGameHighScoreDialog::Name | KGameHighScoreDialog::Date, this);
    dialog->addField(KGameHighScoreDialog::Time, i18nc("@title:column time plus penalties", "Time with Penalties"), QStringLiteral("Time"));
    dialog->initFromDifficulty(m_difficulty);
    dialog->hideField(KGameHighScoreDialog::Score);
    return dialog;
}

void MainWindow::showSettings()
{
    if (KConfigDialog::showDialog(QStringLiteral("settings"))) {
        return;
    }
    auto *dialog = new KConfigDialog(this, QStringLiteral("settings"), m_settings);
    auto *page = new QWidget;
    auto *pageLayout = new QVBoxLayout(page);
    auto *errorCheck = new QCheckBox(i18nc("@option:check", "Highlight wrong tiles"), page);
    errorCheck->setWhatsThis(i18nc("@info:whatsthis", "Highlight wrong tiles as soon as they are placed."));
    errorCheck->setObjectName(QStringLiteral("kcfg_ErrorCheck")); // KConfigXT binds by name
    pageLayout->addWidget(errorCheck);
    pageLayout->addStretch();
    dialog->addPage(page, i18nc("@title:tab", "Gameplay"), QStringLiteral("games-config-options"));
    dialog->show();
}
}

#include "moc_mainwindow.cpp"
