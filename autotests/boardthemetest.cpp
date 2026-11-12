/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardtheme.h"
#include <QMetaProperty>
#include <QSignalSpy>
#include <QTest>
#include <array>
#include <memory>
#include <vector>

using namespace KrossMath;

namespace
{

QStringList colorNames()
{
    return {
        QStringLiteral("cellColor"),
        QStringLiteral("givenColor"),
        QStringLiteral("errorColor"),
        QStringLiteral("tileColor"),
        QStringLiteral("hoverColor"),
    };
}

/// A distinct colour per property, so a miswired getter or setter shows.
QColor colorFor(int index)
{
    return {10 + index, 20 + 2 * index, 30 + 3 * index};
}

}

class BoardThemeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void eachColorNotifiesOnlyItsOwnSignal()
    {
        BoardTheme theme;
        const QStringList names = colorNames();
        using Setter = void (BoardTheme::*)(const QColor &);
        const std::array<Setter, 5> setters{&BoardTheme::setCellColor,
                                            &BoardTheme::setGivenColor,
                                            &BoardTheme::setErrorColor,
                                            &BoardTheme::setTileColor,
                                            &BoardTheme::setHoverColor};
        const QMetaObject *const meta = theme.metaObject();
        std::vector<std::unique_ptr<QSignalSpy>> spies;
        for (const QString &name : names) {
            const QMetaProperty property = meta->property(meta->indexOfProperty(name.toUtf8().constData()));
            QVERIFY2(property.hasNotifySignal(), qPrintable(name));
            spies.push_back(std::make_unique<QSignalSpy>(&theme, property.notifySignal()));
        }
        for (int changed = 0; changed < names.count(); ++changed) {
            (theme.*setters.at(changed))(colorFor(changed));
            QCOMPARE(theme.property(names.at(changed).toUtf8().constData()).value<QColor>(), colorFor(changed));
            for (int i = 0; i < names.count(); ++i) {
                QCOMPARE(spies.at(i)->count(), i <= changed ? 1 : 0);
            }
        }
        // Setting the same value again stays silent.
        for (int i = 0; i < names.count(); ++i) {
            (theme.*setters.at(i))(colorFor(i));
            QCOMPARE(spies.at(i)->count(), 1);
        }
    }
    // Both start at 1: full speed and the nominal font size.
    void scalesStartAtOneAndNotifyOnChange_data()
    {
        QTest::addColumn<QByteArray>("property");
        QTest::addColumn<qreal>("first");
        QTest::addColumn<qreal>("second");
        QTest::newRow("animationFactor") << QByteArray("animationFactor") << 0.0 << 0.5;
        QTest::newRow("fontScale") << QByteArray("fontScale") << 1.5 << 2.0;
    }
    void scalesStartAtOneAndNotifyOnChange()
    {
        QFETCH(QByteArray, property);
        QFETCH(qreal, first);
        QFETCH(qreal, second);
        BoardTheme theme;
        const auto set = property == "fontScale" ? &BoardTheme::setFontScale : &BoardTheme::setAnimationFactor;
        const QMetaProperty meta = theme.metaObject()->property(theme.metaObject()->indexOfProperty(property.constData()));
        QVERIFY(meta.hasNotifySignal());
        QSignalSpy spy(&theme, meta.notifySignal());
        QCOMPARE(theme.property(property.constData()).toReal(), 1.0);
        (theme.*set)(first);
        QCOMPARE(theme.property(property.constData()).toReal(), first);
        QCOMPARE(spy.count(), 1);
        (theme.*set)(first);
        QCOMPARE(spy.count(), 1);
        (theme.*set)(second);
        QCOMPARE(theme.property(property.constData()).toReal(), second);
        QCOMPARE(spy.count(), 2);
    }
};

QTEST_MAIN(BoardThemeTest)
#include "boardthemetest.moc"
