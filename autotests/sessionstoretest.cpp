/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionstore.h"
#include "testpuzzles.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QStandardPaths>
#include <QTest>
#include <limits>

using namespace KrossMath;
using namespace KrossMathTest;

namespace
{
/// [3] [×] [4] = 12 on Hard, the operator tile first, so the pool is not in sorted order.
/// The given − after it is in no equation, so only the load check can refuse a bad operator there.
SessionState sampleState()
{
    Puzzle p = row();
    p.width = 6;
    p.difficulty = Difficulty::Hard;
    p.grid[1] = OperatorCell{.op = Op::Mul, .given = false};
    p.grid[4] = NumberCell{.value = 12, .given = true};
    p.grid.append(OperatorCell{.op = Op::Sub, .given = true});
    p.pool = {Tile::fromOp(Op::Mul), Tile::fromNumber(4)};
    SessionState s;
    s.puzzle = p;
    s.placements = {{.cellIndex = 1, .tileIndex = 0}, {.cellIndex = 2, .tileIndex = 1}};
    s.elapsedSeconds = 91;
    s.hints = 1;
    s.errors = 2;
    s.errorCheck = false;
    return s;
}

/// The entry @p key set to @p value; a null value removes it.
QVariantMap entry(const char *key, const QString &value)
{
    return {{QString::fromLatin1(key), value}};
}
}

class SessionStoreTest : public QObject
{
    Q_OBJECT

    static KSharedConfig::Ptr freshConfig()
    {
        auto config = KSharedConfig::openConfig(QStringLiteral("krossmathstoretest"), KConfig::SimpleConfig);
        config->deleteGroup(QStringLiteral("Session"));
        return config;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(sampleState().puzzle.isValid());
    }
    void emptyStoreHasNothing()
    {
        SessionStore store(freshConfig());
        QVERIFY(!store.load().has_value());
    }
    void roundTripSurvivesReopening()
    {
        const SessionState original = sampleState();
        {
            SessionStore store(freshConfig());
            store.save(original);
            // save() must write to disk at once.
            KConfig config(QStringLiteral("krossmathstoretest"), KConfig::SimpleConfig);
            QVERIFY(config.group(QStringLiteral("Session")).exists());
        }
        // A second store on the same file stands in for a restart.
        SessionStore reopened(KSharedConfig::openConfig(QStringLiteral("krossmathstoretest"), KConfig::SimpleConfig));
        const auto loaded = reopened.load();
        QVERIFY(loaded.has_value());
        QCOMPARE(*loaded, original);
    }
    void clearRemovesTheSave()
    {
        SessionStore store(freshConfig());
        store.save(sampleState());
        store.clear();
        QVERIFY(!store.load().has_value());
    }
    void acceptsASaveAtTheScoreLimit()
    {
        SessionState state = sampleState();
        state.elapsedSeconds = std::numeric_limits<int>::max() - 25; // one hint and two errors
        SessionStore store(freshConfig());
        store.save(state);
        QCOMPARE(store.load(), state);
    }
    // Entries of a valid save changed, or removed when the value is null.
    void aBadEntryIsRefusedAndCleared_data()
    {
        QTest::addColumn<QVariantMap>("entries");
        QTest::addColumn<QByteArray>("message");
        const QByteArray difficulty = "Refusing a saved game: the difficulty is not one this build knows";
        const QByteArray field = "Refusing a saved game: a required field is missing, mistyped or negative";
        const QByteArray overflow = "Refusing a saved game: its counters overflow the score";
        const QByteArray puzzle = "Refusing a saved game: its puzzle is not valid";
        const auto grid = [](const char *cells) {
            return entry("Grid", QLatin1String(cells));
        };

        QTest::newRow("unknown difficulty") << entry("Difficulty", QStringLiteral("17")) << difficulty;
        QTest::newRow("fractional difficulty") << entry("Difficulty", QStringLiteral("2.5")) << difficulty;
        QTest::newRow("no difficulty") << entry("Difficulty", QString()) << difficulty;
        QTest::newRow("negative time") << entry("ElapsedSeconds", QStringLiteral("-1")) << field;
        QTest::newRow("time too large") << entry("ElapsedSeconds", QStringLiteral("2147483648")) << field;
        QTest::newRow("text hints") << entry("Hints", QStringLiteral("many")) << field;
        QTest::newRow("no errors") << entry("Errors", QString()) << field;
        QTest::newRow("a cell without a tile") << entry("Cells", QStringLiteral("2,7,9")) << field;
        QTest::newRow("hints overflow the score") << entry("Hints", QStringLiteral("2147483647")) << overflow;
        // Only the sum overflows.
        QTest::newRow("time and penalty overflow") << entry("ElapsedSeconds", QStringLiteral("2147483640")) << overflow;

        QTest::newRow("no width") << entry("Width", QString()) << puzzle;
        QTest::newRow("no grid") << entry("Grid", QString()) << puzzle;
        QTest::newRow("no equations") << entry("Equations", QString()) << puzzle;
        QTest::newRow("no pool") << entry("Pool", QString()) << puzzle;
        QTest::newRow("no blanks") << QVariantMap{{QStringLiteral("Grid"), QStringLiteral("1,3,1,2,2,1,1,4,1,3,0,0,1,12,1,2,1,1")},
                                                  {QStringLiteral("Pool"), QLatin1String("")}}
                                   << puzzle;
        // -6 × -1 is the six cells of the grid.
        QTest::newRow("negative size") << QVariantMap{{QStringLiteral("Width"), QStringLiteral("-6")}, {QStringLiteral("Height"), QStringLiteral("-1")}}
                                       << puzzle;
        // 3846 × 6700417 wraps to 6 in 32 bits.
        QTest::newRow("size that wraps to the grid's")
            << QVariantMap{{QStringLiteral("Width"), QStringLiteral("3846")}, {QStringLiteral("Height"), QStringLiteral("6700417")}} << puzzle;
        QTest::newRow("grid not in threes") << grid("1,3,1,2,2,0,1,4,0,3,0,0,1,12,1,2,1") << puzzle;
        QTest::newRow("unknown cell kind") << grid("4,3,1,2,2,0,1,4,0,3,0,0,1,12,1,2,1,1") << puzzle;
        QTest::newRow("negative cell kind") << grid("-1,3,1,2,2,0,1,4,0,3,0,0,1,12,1,2,1,1") << puzzle;
        QTest::newRow("unknown operator") << grid("1,3,1,2,2,0,1,4,0,3,0,0,1,12,1,2,4,1") << puzzle;
        QTest::newRow("negative operator") << grid("1,3,1,2,2,0,1,4,0,3,0,0,1,12,1,2,-1,1") << puzzle;
        QTest::newRow("number above the level") << grid("1,51,1,2,2,0,1,4,0,3,0,0,1,204,1,2,1,1") << puzzle;
        // The product wraps to 1 in 32 bits.
        QTest::newRow("huge numbers") << QVariantMap{{QStringLiteral("Grid"), QStringLiteral("1,2147483647,1,2,2,0,1,2147483647,0,3,0,0,1,1,1,2,1,1")},
                                                     {QStringLiteral("Pool"), QStringLiteral("1,2,0,2147483647")}}
                                      << puzzle;
        QTest::newRow("wrong result") << grid("1,3,1,2,2,0,1,4,0,3,0,0,1,13,1,2,1,1") << puzzle;
        QTest::newRow("equation off the grid") << entry("Equations", QStringLiteral("0,1,2,3,6")) << puzzle;
        QTest::newRow("equation before the grid") << entry("Equations", QStringLiteral("-1,1,2,3,4")) << puzzle;
        QTest::newRow("unknown tile kind") << entry("Pool", QStringLiteral("2,2,0,4")) << puzzle;
        QTest::newRow("unknown tile operator") << entry("Pool", QStringLiteral("1,7,0,4")) << puzzle;
        QTest::newRow("pool that does not fit the blanks") << entry("Pool", QStringLiteral("0,4,0,4")) << puzzle;
    }
    void aBadEntryIsRefusedAndCleared()
    {
        QFETCH(QVariantMap, entries);
        QFETCH(QByteArray, message);
        auto config = freshConfig();
        SessionStore store(config);
        store.save(sampleState());
        KConfigGroup group = config->group(QStringLiteral("Session"));
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
            const QString value = it.value().toString();
            if (value.isNull()) {
                group.deleteEntry(it.key());
            } else {
                group.writeEntry(it.key(), value);
            }
        }
        QTest::ignoreMessage(QtWarningMsg, message.constData());
        QVERIFY(!store.load().has_value());
        // Erased, not just refused on each read.
        QVERIFY(!config->group(QStringLiteral("Session")).exists());
    }
};

QTEST_GUILESS_MAIN(SessionStoreTest)
#include "sessionstoretest.moc"
