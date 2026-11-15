/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "gamesession.h"
#include "sessionstore.h"
#include <KConfigWatcher>
#include <KXmlGuiWindow>
#include <memory>

class KGameDifficulty;
class KGameDifficultyLevel;
class KGameHighScoreDialog;
class KMessageWidget;
class KrossMathSettings;
class KToggleAction;
class QAction;
class QLabel;
class QQuickWidget;

namespace KrossMath
{
class BoardController;
class BoardTheme;
class PuzzleProvider;

/// The main window: owns the game and hands the board its controller and theme.
class MainWindow : public KXmlGuiWindow
{
    Q_OBJECT
public:
    explicit MainWindow(std::unique_ptr<PuzzleProvider> provider, QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void applyPaletteToTheme();
    void applyAnimationFactorToTheme();
    void applyFontScaleToTheme();
    void setupActions();
    void newGame();
    void newGameAt(Difficulty difficulty);
    void restartGame();
    void dropSaveAndNotice();
    void togglePause(bool paused);
    void showHighscores();
    /// Both high score dialogs must share the same columns and group.
    [[nodiscard]] std::unique_ptr<KGameHighScoreDialog> createHighScoreDialog();
    void showSettings();
    void onDifficultySelected(const KGameDifficultyLevel *level);
    void updateStatusBar();
    void onWon(int score);
    void onFilledWithMistakes();
    void onBoardChanged();

    bool eventFilter(QObject *watched, QEvent *event) override;
    bool event(QEvent *event) override;
    bool queryClose() override;

    const std::unique_ptr<PuzzleProvider> m_provider;
    KrossMathSettings *const m_settings;
    // Declared after what it borrows, so it is destroyed first.
    std::unique_ptr<GameSession> m_session;
    BoardTheme *const m_theme;
    BoardController *const m_controller;
    QQuickWidget *const m_view;
    // Not owned: the process-wide singleton.
    KGameDifficulty *const m_difficulty;
    SessionStore m_store;
    KConfigWatcher::Ptr m_globalsWatcher;
    QLabel *const m_timeLabel;
    QLabel *const m_penaltyLabel;
    KMessageWidget *const m_mistakesWidget;
    QAction *m_restartAction = nullptr;
    QAction *m_hintAction = nullptr;
    KToggleAction *m_pauseAction = nullptr;
};

}
