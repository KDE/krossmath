/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionstore.h"
#include "generator.h"
#include "testpuzzles.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTest>
#include <algorithm>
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
    s.puzzle = std::move(p);
    s.placements = {{.cellIndex = 1, .tileIndex = 0}, {.cellIndex = 2, .tileIndex = 1}};
    s.elapsedSeconds = 91;
    s.hints = 1;
    s.errors = 2;
    s.errorCheck = false;
    return s;
}

QJsonValue edited(const QJsonValue &json, QStringList path, const QJsonValue &value)
{
    if (path.isEmpty()) {
        return value;
    }
    const QString step = path.takeFirst();
    if (json.isArray()) {
        QJsonArray array = json.toArray();
        const int i = step.toInt();
        if (path.isEmpty() && value.isUndefined()) {
            array.removeAt(i);
        } else {
            array.replace(i, edited(array.at(i), path, value));
        }
        return array;
    }
    QJsonObject object = json.toObject();
    if (path.isEmpty() && value.isUndefined()) {
        object.remove(step);
    } else {
        object.insert(step, edited(object.value(step), path, value));
    }
    return object;
}

QJsonValue text(const char *value)
{
    return QJsonValue(QLatin1String(value));
}

/// The value at @p path in the save.
QJsonValue valueAt(QJsonValue json, const QString &path)
{
    const QStringList steps = path.split(QLatin1Char('/'));
    for (const QString &step : steps) {
        json = json.isArray() ? json.toArray().at(step.toInt()) : json.toObject().value(step);
    }
    return json;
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
        QTest::failOnWarning(QRegularExpression(QStringLiteral(".")));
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
    void theSaveIsReadableText()
    {
        auto config = freshConfig();
        SessionStore(config).save(sampleState());
        const QString game = config->group(QStringLiteral("Session")).readEntry("Game", QString());
        QVERIFY2(game.contains(QLatin1String("\"difficulty\":\"hard\"")), qPrintable(game));
        QVERIFY2(game.contains(QLatin1String("{\"given\":false,\"kind\":\"operator\",\"op\":\"mul\"}")), qPrintable(game));
    }
    // The names are the format of the save, so each is pinned where it is written.
    void everyNameRoundTrips()
    {
        const auto writes = [](const SessionState &state, const QString &path, const QJsonValue &expected) {
            auto config = freshConfig();
            SessionStore store(config);
            store.save(state);
            const QString game = config->group(QStringLiteral("Session")).readEntry("Game", QString());
            return valueAt(QJsonDocument::fromJson(game.toUtf8()).object(), path) == expected && store.load() == state;
        };
        const QString kind = QStringLiteral("kind");

        const std::pair<Difficulty, const char *> levels[] = {{Difficulty::Easy, "easy"},
                                                              {Difficulty::Medium, "medium"},
                                                              {Difficulty::Hard, "hard"},
                                                              {Difficulty::VeryHard, "veryHard"}};
        for (const auto &[difficulty, name] : levels) {
            const auto puzzle = generate(difficulty, 1);
            QVERIFY(puzzle.has_value());
            QVERIFY2(writes(saveOf(*puzzle), QStringLiteral("puzzle/difficulty"), text(name)), name);
        }
        const auto puzzle = generate(Difficulty::Easy, 1);
        QVERIFY(puzzle.has_value());
        const auto spacer = std::ranges::find(puzzle->grid, Cell(Spacer{})) - puzzle->grid.cbegin();
        QVERIFY(spacer < puzzle->grid.size());
        QVERIFY(writes(saveOf(*puzzle), QStringLiteral("puzzle/grid/%1").arg(spacer), QJsonObject({{kind, text("spacer")}})));

        const std::pair<Op, const char *> ops[] = {{Op::Add, "add"}, {Op::Sub, "sub"}, {Op::Mul, "mul"}, {Op::Div, "div"}};
        for (const auto &[op, name] : ops) {
            SessionState state = sampleState();
            state.puzzle.grid[5] = OperatorCell{.op = op, .given = true};
            const QJsonObject cell = QJsonObject({{kind, text("operator")}, {QStringLiteral("op"), text(name)}, {QStringLiteral("given"), true}});
            QVERIFY2(writes(state, QStringLiteral("puzzle/grid/5"), cell), name);
        }
        const SessionState state = sampleState();
        QVERIFY(writes(state,
                       QStringLiteral("puzzle/grid/4"),
                       QJsonObject({{kind, text("number")}, {QStringLiteral("value"), 12}, {QStringLiteral("given"), true}})));
        QVERIFY(writes(state, QStringLiteral("puzzle/grid/3"), QJsonObject({{kind, text("equals")}})));
        QVERIFY(writes(state, QStringLiteral("puzzle/pool/0"), QJsonObject({{kind, text("operator")}, {QStringLiteral("op"), text("mul")}})));
        QVERIFY(writes(state, QStringLiteral("puzzle/pool/1"), QJsonObject({{kind, text("number")}, {QStringLiteral("value"), 4}})));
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
    void anOldSaveIsRefusedAndCleared()
    {
        auto config = freshConfig();
        config->group(QStringLiteral("Session")).writeEntry("Grid", QStringLiteral("1,3,1"));
        SessionStore store(config);
        QTest::ignoreMessage(QtWarningMsg, "Refusing a saved game: it cannot be read");
        QVERIFY(!store.load().has_value());
        QVERIFY(!config->group(QStringLiteral("Session")).exists());
    }
    void saveDropsOldEntries()
    {
        auto config = freshConfig();
        config->group(QStringLiteral("Session")).writeEntry("Grid", QStringLiteral("1,3,1"));
        SessionStore(config).save(sampleState());
        QVERIFY(!config->group(QStringLiteral("Session")).hasKey("Grid"));
    }
    // Values of a valid save changed, or removed when undefined.
    void aBadEntryIsRefusedAndCleared_data()
    {
        QTest::addColumn<QVariantMap>("edits");
        QTest::addColumn<QByteArray>("message");
        const QByteArray unreadable = "Refusing a saved game: it cannot be read";
        const QByteArray overflow = "Refusing a saved game: its counters overflow the score";
        const QByteArray puzzle = "Refusing a saved game: its puzzle is not valid";
        const QJsonValue removed(QJsonValue::Undefined);
        // The value at path set to value; an empty path stands for the raw text of the save.
        const auto edit = [](const char *path, const QJsonValue &value) {
            return QVariantMap{{QString::fromLatin1(path), QVariant::fromValue(value)}};
        };

        QTest::newRow("not JSON") << edit("", text("{")) << unreadable;
        QTest::newRow("not an object") << edit("", text("[]")) << unreadable;
        QTest::newRow("unknown difficulty") << edit("puzzle/difficulty", text("impossible")) << unreadable;
        QTest::newRow("difficulty as a number") << edit("puzzle/difficulty", 3) << unreadable;
        QTest::newRow("no difficulty") << edit("puzzle/difficulty", removed) << unreadable;
        QTest::newRow("negative time") << edit("elapsedSeconds", -1) << unreadable;
        QTest::newRow("time too large") << edit("elapsedSeconds", 2147483648.0) << unreadable;
        // 2^32 + 91 would wrap to a valid 91.
        QTest::newRow("time that wraps") << edit("elapsedSeconds", 4294967387.0) << unreadable;
        QTest::newRow("fractional time") << edit("elapsedSeconds", 2.5) << unreadable;
        QTest::newRow("text hints") << edit("hints", text("many")) << unreadable;
        QTest::newRow("no errors") << edit("errors", removed) << unreadable;
        QTest::newRow("no width") << edit("puzzle/width", removed) << unreadable;
        QTest::newRow("no grid") << edit("puzzle/grid", removed) << unreadable;
        QTest::newRow("no equations") << edit("puzzle/equations", removed) << unreadable;
        QTest::newRow("no pool") << edit("puzzle/pool", removed) << unreadable;
        QTest::newRow("grid not a list") << edit("puzzle/grid", QJsonObject()) << unreadable;
        QTest::newRow("unknown cell kind") << edit("puzzle/grid/0/kind", text("wall")) << unreadable;
        QTest::newRow("unknown operator") << edit("puzzle/grid/5/op", text("pow")) << unreadable;
        QTest::newRow("operator as a number") << edit("puzzle/grid/1/op", 2) << unreadable;
        QTest::newRow("given as text") << edit("puzzle/grid/0/given", text("yes")) << unreadable;
        QTest::newRow("number as text") << edit("puzzle/grid/0/value", text("3")) << unreadable;
        QTest::newRow("equation of four cells") << edit("puzzle/equations/0/4", removed) << unreadable;
        QTest::newRow("equation index as text") << edit("puzzle/equations/0/0", text("0")) << unreadable;
        QTest::newRow("unknown tile kind") << edit("puzzle/pool/0/kind", text("joker")) << unreadable;
        QTest::newRow("unknown tile operator") << edit("puzzle/pool/0/op", text("pow")) << unreadable;
        QTest::newRow("a placement without a tile") << edit("placements/0/tile", removed) << unreadable;

        QTest::newRow("hints overflow the score") << edit("hints", 2147483647) << overflow;
        // Only the sum overflows.
        QTest::newRow("time and penalty overflow") << edit("elapsedSeconds", 2147483640) << overflow;

        QVariantMap noBlanks = edit("puzzle/grid/1/given", true);
        noBlanks.insert(edit("puzzle/grid/2/given", true));
        noBlanks.insert(edit("puzzle/pool", QJsonArray()));
        QTest::newRow("no blanks") << noBlanks << puzzle;
        // -6 × -1 is the six cells of the grid.
        QVariantMap negativeSize = edit("puzzle/width", -6);
        negativeSize.insert(edit("puzzle/height", -1));
        QTest::newRow("negative size") << negativeSize << puzzle;
        // 3846 × 6700417 wraps to 6 in 32 bits.
        QVariantMap wrappingSize = edit("puzzle/width", 3846);
        wrappingSize.insert(edit("puzzle/height", 6700417));
        QTest::newRow("size that wraps to the grid's") << wrappingSize << puzzle;
        QVariantMap aboveLevel = edit("puzzle/grid/0/value", 51);
        aboveLevel.insert(edit("puzzle/grid/4/value", 204));
        QTest::newRow("number above the level") << aboveLevel << puzzle;
        // The product wraps to 1 in 32 bits.
        QVariantMap huge = edit("puzzle/grid/0/value", 2147483647);
        huge.insert(edit("puzzle/grid/2/value", 2147483647));
        huge.insert(edit("puzzle/grid/4/value", 1));
        huge.insert(edit("puzzle/pool/1/value", 2147483647));
        QTest::newRow("huge numbers") << huge << puzzle;
        QTest::newRow("wrong result") << edit("puzzle/grid/4/value", 13) << puzzle;
        QTest::newRow("equation off the grid") << edit("puzzle/equations/0/4", 6) << puzzle;
        QTest::newRow("equation before the grid") << edit("puzzle/equations/0/0", -1) << puzzle;
        QTest::newRow("pool that does not fit the blanks")
            << edit("puzzle/pool/0", QJsonObject{{QStringLiteral("kind"), text("number")}, {QStringLiteral("value"), 4}}) << puzzle;
    }
    void aBadEntryIsRefusedAndCleared()
    {
        QFETCH(QVariantMap, edits);
        QFETCH(QByteArray, message);
        auto config = freshConfig();
        SessionStore store(config);
        store.save(sampleState());
        KConfigGroup group = config->group(QStringLiteral("Session"));
        QString game;
        if (edits.contains(QString())) {
            game = edits.value(QString()).value<QJsonValue>().toString();
        } else {
            QJsonValue json = QJsonDocument::fromJson(group.readEntry("Game", QString()).toUtf8()).object();
            for (auto it = edits.cbegin(); it != edits.cend(); ++it) {
                json = edited(json, it.key().split(QLatin1Char('/')), it.value().value<QJsonValue>());
            }
            game = QString::fromUtf8(QJsonDocument(json.toObject()).toJson(QJsonDocument::Compact));
        }
        group.writeEntry("Game", game);
        QTest::ignoreMessage(QtWarningMsg, message.constData());
        QVERIFY(!store.load().has_value());
        // Erased, not just refused on each read.
        QVERIFY(!config->group(QStringLiteral("Session")).exists());
    }
};

QTEST_GUILESS_MAIN(SessionStoreTest)
#include "sessionstoretest.moc"
