/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QColor>
#include <QObject>
#include <QProperty>
#include <QQmlEngine>

namespace KrossMath
{

/// The board colours that need KColorScheme, and its scale factors, set by the main window.
class BoardTheme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Set by the main window")
    Q_PROPERTY(QColor cellColor READ cellColor NOTIFY cellColorChanged)
    Q_PROPERTY(QColor givenColor READ givenColor NOTIFY givenColorChanged)
    Q_PROPERTY(QColor errorColor READ errorColor NOTIFY errorColorChanged)
    Q_PROPERTY(QColor tileColor READ tileColor NOTIFY tileColorChanged)
    Q_PROPERTY(QColor hoverColor READ hoverColor NOTIFY hoverColorChanged)
    Q_PROPERTY(qreal animationFactor READ animationFactor NOTIFY animationFactorChanged)
    Q_PROPERTY(qreal fontScale READ fontScale NOTIFY fontScaleChanged)
public:
    using QObject::QObject;

    [[nodiscard]] QColor cellColor() const
    {
        return m_cellColor;
    }
    void setCellColor(const QColor &color)
    {
        m_cellColor = color;
    }
    [[nodiscard]] QColor givenColor() const
    {
        return m_givenColor;
    }
    void setGivenColor(const QColor &color)
    {
        m_givenColor = color;
    }
    [[nodiscard]] QColor errorColor() const
    {
        return m_errorColor;
    }
    void setErrorColor(const QColor &color)
    {
        m_errorColor = color;
    }
    [[nodiscard]] QColor tileColor() const
    {
        return m_tileColor;
    }
    void setTileColor(const QColor &color)
    {
        m_tileColor = color;
    }
    [[nodiscard]] QColor hoverColor() const
    {
        return m_hoverColor;
    }
    void setHoverColor(const QColor &color)
    {
        m_hoverColor = color;
    }
    [[nodiscard]] qreal animationFactor() const
    {
        return m_animationFactor;
    }
    /// 0.0 when animations are turned off.
    void setAnimationFactor(qreal factor)
    {
        m_animationFactor = factor;
    }
    [[nodiscard]] qreal fontScale() const
    {
        return m_fontScale;
    }
    /// 1.0 at the default font size.
    void setFontScale(qreal scale)
    {
        m_fontScale = scale;
    }

Q_SIGNALS:
    void cellColorChanged();
    void givenColorChanged();
    void errorColorChanged();
    void tileColorChanged();
    void hoverColorChanged();
    void animationFactorChanged();
    void fontScaleChanged();

private:
    Q_OBJECT_BINDABLE_PROPERTY(BoardTheme, QColor, m_cellColor, &BoardTheme::cellColorChanged)
    Q_OBJECT_BINDABLE_PROPERTY(BoardTheme, QColor, m_givenColor, &BoardTheme::givenColorChanged)
    Q_OBJECT_BINDABLE_PROPERTY(BoardTheme, QColor, m_errorColor, &BoardTheme::errorColorChanged)
    Q_OBJECT_BINDABLE_PROPERTY(BoardTheme, QColor, m_tileColor, &BoardTheme::tileColorChanged)
    Q_OBJECT_BINDABLE_PROPERTY(BoardTheme, QColor, m_hoverColor, &BoardTheme::hoverColorChanged)
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(BoardTheme, qreal, m_animationFactor, 1.0, &BoardTheme::animationFactorChanged)
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(BoardTheme, qreal, m_fontScale, 1.0, &BoardTheme::fontScaleChanged)
};

}
