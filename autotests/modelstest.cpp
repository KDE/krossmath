/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardmodel.h"
#include "poolmodel.h"
#include "testpuzzles.h"
#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace KrossMath;
using namespace KrossMathTest;

class ModelsTest : public QObject
{
    Q_OBJECT

    struct Fixture : SessionFixture {
        BoardModel board;
        PoolModel pool;
        explicit Fixture(Puzzle puzzle = decoyRow(), bool errorCheck = true)
            : SessionFixture(std::move(puzzle), errorCheck)
        {
            board.setSession(&session);
            pool.setSession(&session);
            session.newGame(Difficulty::Easy); // the canned provider answers synchronously
        }
    };

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }
    void modelContractsHold()
    {
        // QAbstractItemModelTester asserts on contract violations.
        Fixture f;
        QAbstractItemModelTester boardTester(&f.board, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester poolTester(&f.pool, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(f.board.rowCount(), 5);
        QCOMPARE(f.pool.rowCount(), 2);
    }
    // The window builds the controller before it has a game.
    void aModelWithoutASessionIsEmpty()
    {
        BoardModel board;
        PoolModel pool;
        QAbstractItemModelTester boardTester(&board, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester poolTester(&pool, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(board.rowCount(), 0);
        QCOMPARE(pool.rowCount(), 0);
        QCOMPARE(board.gridColumns(), 0);
        QCOMPARE(board.gridRows(), 0);
        QVERIFY(!board.index(0, 0).data(BoardModel::TextRole).isValid());
        QVERIFY(!pool.index(0, 0).data(PoolModel::TextRole).isValid());
    }
    void boardRolesReadThePosition()
    {
        Fixture f;
        const auto kindAt = [&f](int cell) {
            return f.board.index(cell, 0).data(BoardModel::KindRole).toInt();
        };
        QCOMPARE(kindAt(0), static_cast<int>(CellKind::Number));
        QCOMPARE(kindAt(1), static_cast<int>(CellKind::Operator));
        QCOMPARE(kindAt(3), static_cast<int>(CellKind::Equals));
        // A null QVariant reads as 0, which must be Spacer.
        QCOMPARE(kindAt(99), static_cast<int>(CellKind::Spacer));

        QCOMPARE(f.board.index(0, 0).data(BoardModel::TextRole).toString(), QStringLiteral("3"));
        QCOMPARE(f.board.index(1, 0).data(BoardModel::TextRole).toString(), QStringLiteral("+"));
        QCOMPARE(f.board.index(3, 0).data(BoardModel::TextRole).toString(), QStringLiteral("="));
        QVERIFY(f.board.index(2, 0).data(BoardModel::TextRole).toString().isEmpty()); // an empty blank

        QVERIFY(f.board.index(0, 0).data(BoardModel::GivenRole).toBool());
        QVERIFY(!f.board.index(2, 0).data(BoardModel::GivenRole).toBool());
        QVERIFY(!f.board.index(2, 0).data(BoardModel::FilledRole).toBool());
        QVERIFY(!f.board.index(2, 0).data(BoardModel::ErrorRole).toBool());

        QVERIFY(f.session.place(2, 0)); // the 4 the cell wants
        QCOMPARE(f.board.index(2, 0).data(BoardModel::TextRole).toString(), QStringLiteral("4"));
        QVERIFY(f.board.index(2, 0).data(BoardModel::FilledRole).toBool());
    }
    void poolRolesReadThePosition()
    {
        Fixture f;
        QCOMPARE(f.pool.index(0, 0).data(PoolModel::TextRole).toString(), QStringLiteral("4"));
        QVERIFY(!f.pool.index(0, 0).data(PoolModel::UsedRole).toBool());
        QVERIFY(f.session.place(2, 0));
        QVERIFY(f.pool.index(0, 0).data(PoolModel::UsedRole).toBool());
        QCOMPARE(f.pool.index(0, 0).data(PoolModel::TileKeyRole).toString(), QStringLiteral("number"));

        Puzzle withOperator = decoyRow();
        withOperator.pool = {Tile::fromNumber(7), Tile::fromOp(Op::Div)};
        Fixture g(withOperator);
        QCOMPARE(g.pool.index(1, 0).data(PoolModel::TileKeyRole).toString(), QStringLiteral("operator"));
    }
    void anErrorMarkArrivesOnItsOwnRole()
    {
        Fixture f;
        QSignalSpy boardSpy(&f.board, &QAbstractItemModel::dataChanged);
        QVERIFY(f.session.place(2, 1)); // the decoy 5, with error checking on
        QVERIFY(f.board.index(2, 0).data(BoardModel::ErrorRole).toBool());
        // The tile arriving, then the mark.
        QCOMPARE(boardSpy.count(), 2);
        QCOMPARE(boardSpy.at(1).at(2).value<QList<int>>(), (QList<int>{BoardModel::ErrorRole, BoardModel::DescriptionRole}));
    }
    void aMoveArrivesAsDataChangedOverTheRightRoles()
    {
        Fixture f(decoyRow(), false); // no error checking: one signal per move
        QAbstractItemModelTester boardTester(&f.board, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester poolTester(&f.pool, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QSignalSpy boardSpy(&f.board, &QAbstractItemModel::dataChanged);
        QSignalSpy poolSpy(&f.pool, &QAbstractItemModel::dataChanged);

        // The decoy: the right tile would win, and clearCell() needs a running game.
        QVERIFY(f.session.place(2, 1));
        QCOMPARE(boardSpy.count(), 1);
        const auto placeRoles = boardSpy.at(0).at(2).value<QList<int>>();
        QVERIFY(placeRoles.contains(BoardModel::TextRole));
        QVERIFY(placeRoles.contains(BoardModel::FilledRole));
        QVERIFY(placeRoles.contains(BoardModel::ErrorRole));
        // The same move uses the tile.
        QCOMPARE(poolSpy.count(), 1);
        QCOMPARE(poolSpy.at(0).at(2).value<QList<int>>(), (QList<int>{PoolModel::UsedRole, PoolModel::DescriptionRole}));

        QVERIFY(f.session.clearCell(2));
        QCOMPARE(boardSpy.count(), 2);
        QCOMPARE(boardSpy.at(1).at(2).value<QList<int>>(), placeRoles);
        QCOMPARE(poolSpy.count(), 2);
    }
    void aPositionResetResetsBothModels()
    {
        Fixture f;
        QAbstractItemModelTester boardTester(&f.board, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester poolTester(&f.pool, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy boardResetSpy(&f.board, &BoardModel::boardReset);
        QSignalSpy poolResetSpy(&f.pool, &QAbstractItemModel::modelReset);

        QVERIFY(f.session.place(2, 0));
        f.session.restart();
        QCOMPARE(boardResetSpy.count(), 1);
        QCOMPARE(poolResetSpy.count(), 1);
        QVERIFY(!f.board.index(2, 0).data(BoardModel::FilledRole).toBool());
        QVERIFY(!f.pool.index(0, 0).data(PoolModel::UsedRole).toBool());
    }
    void aSwappedOutSessionNoLongerReachesTheModels()
    {
        Fixture f;
        RunningSession other;
        f.board.setSession(&other.session);
        f.pool.setSession(&other.session);
        QSignalSpy boardChanged(&f.board, &QAbstractItemModel::dataChanged);
        QSignalSpy boardReset(&f.board, &QAbstractItemModel::modelReset);
        QSignalSpy gridReset(&f.board, &BoardModel::boardReset);
        QSignalSpy poolChanged(&f.pool, &QAbstractItemModel::dataChanged);
        QSignalSpy poolReset(&f.pool, &QAbstractItemModel::modelReset);

        QVERIFY(f.session.place(2, 1)); // the decoy 5: a tile in, a mark on, a tile used
        f.session.restart(); // positionReset
        QCOMPARE(boardChanged.count(), 0);
        QCOMPARE(boardReset.count(), 0);
        QCOMPARE(gridReset.count(), 0);
        QCOMPARE(poolChanged.count(), 0);
        QCOMPARE(poolReset.count(), 0);
    }
    // QML reads both through the metaobject.
    void boardGeometryIsQmlVisible()
    {
        Puzzle p = decoyRow();
        p.width = 5;
        p.height = 1;
        Fixture f(p);
        QCOMPARE(f.board.property("gridColumns").toInt(), 5);
        QCOMPARE(f.board.property("gridRows").toInt(), 1);
    }
};

QTEST_MAIN(ModelsTest)
#include "modelstest.moc"
