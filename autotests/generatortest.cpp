/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "generator.h"
#include "difficulty.h"
#include "solver.h"
#include <QHash>
#include <QTest>
#include <array>

using namespace KrossMath;

namespace
{
constexpr int kSeeds = 200;

/// Every operator on the solved boards of seeds 1..kSeeds.
/// directStarts counts the equations with exactly one blank.
struct OpCensus {
    QHash<Op, int> placed;
    int boards = 0;
    int boardsWithMul = 0;
    int boardsWithDiv = 0;
    int boardsWithAdditive = 0;
    double directStarts = 0;

    [[nodiscard]] int total() const
    {
        int sum = 0;
        for (auto it = placed.cbegin(); it != placed.cend(); ++it) {
            sum += it.value();
        }
        return sum;
    }
    [[nodiscard]] double share(Op op) const
    {
        return total() == 0 ? 0.0 : 100.0 * placed.value(op) / total();
    }
};

[[nodiscard]] QString levelName(Difficulty difficulty)
{
    switch (difficulty) {
    case Difficulty::Easy:
        return QStringLiteral("easy");
    case Difficulty::Medium:
        return QStringLiteral("medium");
    case Difficulty::Hard:
        return QStringLiteral("hard");
    case Difficulty::VeryHard:
        return QStringLiteral("very hard");
    }
    return {};
}

/// Cached: generation is slow.
const OpCensus &census(Difficulty difficulty)
{
    static QHash<Difficulty, OpCensus> cache;
    const auto cached = cache.constFind(difficulty);
    if (cached != cache.constEnd()) {
        return *cached;
    }
    OpCensus out;
    for (quint32 seed = 1; seed <= static_cast<quint32>(kSeeds); ++seed) {
        const auto puzzle = generate(difficulty, seed);
        if (!puzzle.has_value()) {
            continue;
        }
        ++out.boards;
        bool mul = false;
        bool div = false;
        bool additive = false;
        for (const Cell &cell : puzzle->grid) {
            if (const auto *op = std::get_if<OperatorCell>(&cell)) {
                ++out.placed[op->op];
                mul = mul || op->op == Op::Mul;
                div = div || op->op == Op::Div;
                additive = additive || op->op == Op::Add || op->op == Op::Sub;
            }
        }
        // One blank means the player can solve it straight away.
        for (const Equation &eq : puzzle->equations) {
            int unknown = 0;
            for (const int cellIndex : {eq.a(), eq.op(), eq.b(), eq.result()}) {
                unknown += blankTile(puzzle->grid[cellIndex]).has_value() ? 1 : 0;
            }
            out.directStarts += unknown == 1 ? 1 : 0;
        }
        out.boardsWithMul += mul;
        out.boardsWithDiv += div;
        out.boardsWithAdditive += additive;
    }
    return *cache.insert(difficulty, out);
}
}

class GeneratorTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // A generator emitting only x and / would fail the third check.
    void everyHardAndVeryHardBoardCarriesEveryKind()
    {
        for (const Difficulty difficulty : {Difficulty::Hard, Difficulty::VeryHard}) {
            const OpCensus &seen = census(difficulty);
            const QString where = levelName(difficulty);
            QCOMPARE(seen.boards, kSeeds);
            QVERIFY2(seen.boardsWithMul == kSeeds, qPrintable(QStringLiteral("%1: %2 of %3 boards carry x").arg(where).arg(seen.boardsWithMul).arg(kSeeds)));
            QVERIFY2(seen.boardsWithDiv == kSeeds, qPrintable(QStringLiteral("%1: %2 of %3 boards carry /").arg(where).arg(seen.boardsWithDiv).arg(kSeeds)));
            QVERIFY2(seen.boardsWithAdditive == kSeeds,
                     qPrintable(QStringLiteral("%1: %2 of %3 boards carry + or -").arg(where).arg(seen.boardsWithAdditive).arg(kSeeds)));
        }
    }
    // Floors on both sides, so fixing one imbalance cannot cause its opposite.
    void everyOperatorKeepsItsFloor()
    {
        for (const Difficulty difficulty : {Difficulty::Hard, Difficulty::VeryHard}) {
            const OpCensus &seen = census(difficulty);
            const QString where = levelName(difficulty);
            struct Wanted {
                Op op;
                double floorShare;
                const char *symbol;
            };
            const std::array<Wanted, 4> wanted{{{.op = Op::Add, .floorShare = 10.0, .symbol = "+"},
                                                {.op = Op::Sub, .floorShare = 10.0, .symbol = "-"},
                                                {.op = Op::Mul, .floorShare = 15.0, .symbol = "x"},
                                                {.op = Op::Div, .floorShare = 15.0, .symbol = "/"}}};
            for (const auto &want : wanted) {
                QVERIFY2(seen.share(want.op) >= want.floorShare,
                         qPrintable(QStringLiteral("%1: %2 at %3%, floor %4%")
                                        .arg(where, QString::fromLatin1(want.symbol))
                                        .arg(seen.share(want.op), 0, 'f', 1)
                                        .arg(want.floorShare, 0, 'f', 1)));
            }
        }
    }
    // The level with the wider range must not have less of the harder arithmetic.
    void veryHardIsNotQuieterThanHard()
    {
        const OpCensus &hard = census(Difficulty::Hard);
        const OpCensus &veryHard = census(Difficulty::VeryHard);
        const double hardShare = hard.share(Op::Mul) + hard.share(Op::Div);
        const double veryHardShare = veryHard.share(Op::Mul) + veryHard.share(Op::Div);
        QVERIFY2(veryHardShare >= hardShare, qPrintable(QStringLiteral("hard %1%, very hard %2%").arg(hardShare, 0, 'f', 1).arg(veryHardShare, 0, 'f', 1)));
    }
    // Catches a level gaining an operator it should not have yet.
    void easyAndMediumCarryOnlyWhatTheyAllow()
    {
        const OpCensus &easy = census(Difficulty::Easy);
        QCOMPARE(easy.placed.value(Op::Mul), 0);
        QCOMPARE(easy.placed.value(Op::Div), 0);

        const OpCensus &medium = census(Difficulty::Medium);
        QCOMPARE(medium.placed.value(Op::Div), 0);
        QCOMPARE(medium.boardsWithMul, kSeeds);
        QCOMPARE(medium.boardsWithAdditive, kSeeds);
        QVERIFY2(medium.share(Op::Mul) >= 20.0, qPrintable(QStringLiteral("medium: x at %1%, floor 20.0%").arg(medium.share(Op::Mul), 0, 'f', 1)));
    }
    // Equations the givens already solve must get fewer from Easy to Very Hard.
    void directStartsFallStrictlyFromEasyToVeryHard()
    {
        const double easy = census(Difficulty::Easy).directStarts / kSeeds;
        const double medium = census(Difficulty::Medium).directStarts / kSeeds;
        const double hard = census(Difficulty::Hard).directStarts / kSeeds;
        const double veryHard = census(Difficulty::VeryHard).directStarts / kSeeds;
        QVERIFY2(easy > medium, qPrintable(QStringLiteral("easy %1 is not above medium %2").arg(easy).arg(medium)));
        QVERIFY2(medium > hard, qPrintable(QStringLiteral("medium %1 is not above hard %2").arg(medium).arg(hard)));
        QVERIFY2(hard > veryHard, qPrintable(QStringLiteral("hard %1 is not above very hard %2").arg(hard).arg(veryHard)));
    }
    void deterministicForSeed()
    {
        for (const Difficulty difficulty : {Difficulty::Easy, Difficulty::Medium, Difficulty::Hard, Difficulty::VeryHard}) {
            const auto first = generate(difficulty, 42);
            const auto second = generate(difficulty, 42);
            QVERIFY(first.has_value());
            QVERIFY(second.has_value());
            QVERIFY2(*first == *second, qPrintable(levelName(difficulty)));
        }
    }
    void differentSeedsDiffer()
    {
        const auto first = generate(Difficulty::Medium, 1);
        const auto second = generate(Difficulty::Medium, 2);
        QVERIFY(first.has_value() && second.has_value());
        QVERIFY(!(*first == *second));
    }
    void cancellationReturnsEmpty()
    {
        const auto puzzle = generate(Difficulty::VeryHard, 7, [] {
            return true;
        });
        QVERIFY(!puzzle.has_value());
    }
    void veryHardBlanksOperators()
    {
        const auto p = generate(Difficulty::VeryHard, 3);
        QVERIFY(p.has_value());
        const auto opTiles = std::count_if(p->pool.cbegin(), p->pool.cend(), [](const Tile &t) {
            return t.kind == Tile::Kind::Operator;
        });
        QVERIFY(opTiles >= 2 && opTiles <= 3);
    }
    void allSeedsSolvableAndUnique_data()
    {
        QTest::addColumn<int>("difficulty");
        QTest::newRow("easy") << static_cast<int>(Difficulty::Easy);
        QTest::newRow("medium") << static_cast<int>(Difficulty::Medium);
        QTest::newRow("hard") << static_cast<int>(Difficulty::Hard);
        QTest::newRow("very hard") << static_cast<int>(Difficulty::VeryHard);
    }
    void allSeedsSolvableAndUnique()
    {
        QFETCH(int, difficulty);
        for (quint32 seed = 1; seed <= static_cast<quint32>(kSeeds); ++seed) {
            const auto p = generate(Difficulty(difficulty), seed);
            QVERIFY2(p.has_value(), qPrintable(QStringLiteral("seed %1 failed").arg(seed)));
            QVERIFY2(p->isValid(), qPrintable(QStringLiteral("seed %1 invalid").arg(seed)));
            QCOMPARE(countSolutions(*p), 1);
        }
    }
};

QTEST_APPLESS_MAIN(GeneratorTest)
#include "generatortest.moc"
