/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rules.h"
#include <QTest>

using namespace KrossMath;

// apply() works at compile time too.
static_assert(Rules::apply(3, Op::Add, 4) == 7);
static_assert(!Rules::apply(3, Op::Sub, 5).has_value());

class RulesTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void applyValid_data()
    {
        QTest::addColumn<int>("a");
        QTest::addColumn<int>("op");
        QTest::addColumn<int>("b");
        QTest::addColumn<int>("expected");
        QTest::newRow("add") << 3 << static_cast<int>(Op::Add) << 4 << 7;
        QTest::newRow("sub") << 9 << static_cast<int>(Op::Sub) << 4 << 5;
        QTest::newRow("mul") << 3 << static_cast<int>(Op::Mul) << 4 << 12;
        QTest::newRow("div-exact") << 12 << static_cast<int>(Op::Div) << 4 << 3;
    }
    void applyValid()
    {
        QFETCH(int, a);
        QFETCH(int, op);
        QFETCH(int, b);
        QFETCH(int, expected);
        const auto result = Rules::apply(a, Op(op), b);
        QVERIFY(result.has_value());
        QCOMPARE(*result, expected);
    }
    void applyRejectsDomainViolations_data()
    {
        QTest::addColumn<int>("a");
        QTest::addColumn<int>("op");
        QTest::addColumn<int>("b");
        QTest::newRow("sub-zero") << 4 << static_cast<int>(Op::Sub) << 4; // result must be >= 1
        QTest::newRow("sub-negative") << 3 << static_cast<int>(Op::Sub) << 5;
        QTest::newRow("div-inexact") << 13 << static_cast<int>(Op::Div) << 4;
    }
    void applyRejectsDomainViolations()
    {
        QFETCH(int, a);
        QFETCH(int, op);
        QFETCH(int, b);
        QVERIFY(!Rules::apply(a, Op(op), b).has_value());
    }
    void holdsMatchesApply()
    {
        QVERIFY(Rules::holds(3, Op::Add, 4, 7));
        QVERIFY(!Rules::holds(3, Op::Add, 4, 8));
        QVERIFY(!Rules::holds(4, Op::Sub, 4, 0));
        QVERIFY(Rules::holds(12, Op::Div, 3, 4));
    }
};

QTEST_APPLESS_MAIN(RulesTest)
#include "rulestest.moc"
