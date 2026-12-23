/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sessionstore.h"

#include "krossmath_debug.h"
#include "scoring.h"
#include <KConfigGroup>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace KrossMath
{

namespace
{
constexpr QLatin1String kGroup("Session");

// The names in the saved game. One table serves both ways, so they cannot drift apart.
template<typename E, std::size_t N>
using Names = std::array<std::pair<E, QLatin1String>, N>;

constexpr Names<Difficulty, 4> kDifficulties{{
    {Difficulty::Easy, QLatin1String("easy")},
    {Difficulty::Medium, QLatin1String("medium")},
    {Difficulty::Hard, QLatin1String("hard")},
    {Difficulty::VeryHard, QLatin1String("veryHard")},
}};

constexpr Names<Op, 4> kOps{{
    {Op::Add, QLatin1String("add")},
    {Op::Sub, QLatin1String("sub")},
    {Op::Mul, QLatin1String("mul")},
    {Op::Div, QLatin1String("div")},
}};

constexpr Names<CellKind, 4> kCellKinds{{
    {CellKind::Spacer, QLatin1String("spacer")},
    {CellKind::Number, QLatin1String("number")},
    {CellKind::Operator, QLatin1String("operator")},
    {CellKind::Equals, QLatin1String("equals")},
}};

constexpr Names<Tile::Kind, 2> kTileKinds{{
    {Tile::Kind::Number, QLatin1String("number")},
    {Tile::Kind::Operator, QLatin1String("operator")},
}};

template<typename E, std::size_t N>
QJsonValue nameOf(const Names<E, N> &names, E value)
{
    for (const auto &[entry, name] : names) {
        if (entry == value) {
            return name;
        }
    }
    return {};
}

QJsonObject toJson(const Cell &cell)
{
    QJsonObject json{{QLatin1String("kind"), nameOf(kCellKinds, cellKind(cell))}};
    if (const auto *n = std::get_if<NumberCell>(&cell)) {
        json.insert(QLatin1String("value"), n->value);
        json.insert(QLatin1String("given"), n->given);
    } else if (const auto *o = std::get_if<OperatorCell>(&cell)) {
        json.insert(QLatin1String("op"), nameOf(kOps, o->op));
        json.insert(QLatin1String("given"), o->given);
    }
    return json;
}

QJsonObject toJson(const Tile &tile)
{
    QJsonObject json{{QLatin1String("kind"), nameOf(kTileKinds, tile.kind)}};
    if (tile.kind == Tile::Kind::Number) {
        json.insert(QLatin1String("value"), tile.number);
    } else {
        json.insert(QLatin1String("op"), nameOf(kOps, tile.op));
    }
    return json;
}

QJsonArray toJson(const Equation &equation)
{
    QJsonArray json;
    for (const int cell : equation.cells) {
        json.append(cell);
    }
    return json;
}

QJsonObject toJson(const SessionState::Placement &placement)
{
    return {{QLatin1String("cell"), placement.cellIndex}, {QLatin1String("tile"), placement.tileIndex}};
}

// After the overloads for the items: the call inside finds only what is declared before it.
template<typename T>
QJsonArray toJson(const QList<T> &list)
{
    QJsonArray json;
    for (const T &item : list) {
        json.append(toJson(item));
    }
    return json;
}

QJsonObject toJson(const Puzzle &puzzle)
{
    return {
        {QLatin1String("width"), puzzle.width},
        {QLatin1String("height"), puzzle.height},
        {QLatin1String("difficulty"), nameOf(kDifficulties, puzzle.difficulty)},
        {QLatin1String("grid"), toJson(puzzle.grid)},
        {QLatin1String("equations"), toJson(puzzle.equations)},
        {QLatin1String("pool"), toJson(puzzle.pool)},
    };
}

QJsonObject toJson(const SessionState &state)
{
    return {
        {QLatin1String("puzzle"), toJson(state.puzzle)},
        {QLatin1String("placements"), toJson(state.placements)},
        {QLatin1String("elapsedSeconds"), state.elapsedSeconds},
        {QLatin1String("hints"), state.hints},
        {QLatin1String("errors"), state.errors},
        {QLatin1String("scoreEligible"), state.scoreEligible},
        {QLatin1String("errorCheck"), state.errorCheck},
    };
}

QJsonValue field(const QJsonValue &json, const char *key)
{
    return json.toObject().value(QLatin1String(key));
}

// Reads a saved game. Like QDataStream's status, one value of the wrong shape fails the
// whole read, so each step reads on with a neutral value and load() checks once.
class Reader
{
public:
    [[nodiscard]] bool failed() const
    {
        return m_failed;
    }

    SessionState state(const QJsonValue &json)
    {
        return {.puzzle = puzzle(field(json, "puzzle")),
                .placements = list(field(json, "placements"), &Reader::placement),
                .elapsedSeconds = count(field(json, "elapsedSeconds")),
                .hints = count(field(json, "hints")),
                .errors = count(field(json, "errors")),
                .scoreEligible = flag(field(json, "scoreEligible")),
                .errorCheck = flag(field(json, "errorCheck"))};
    }

private:
    Puzzle puzzle(const QJsonValue &json)
    {
        return {.width = number(field(json, "width")),
                .height = number(field(json, "height")),
                .grid = list(field(json, "grid"), &Reader::cell),
                .equations = list(field(json, "equations"), &Reader::equation),
                .pool = list(field(json, "pool"), &Reader::tile),
                .difficulty = oneOf(kDifficulties, field(json, "difficulty"))};
    }

    Cell cell(const QJsonValue &json)
    {
        switch (oneOf(kCellKinds, field(json, "kind"))) {
        case CellKind::Spacer:
            return Spacer{};
        case CellKind::Number:
            return NumberCell{.value = number(field(json, "value")), .given = flag(field(json, "given"))};
        case CellKind::Operator:
            return OperatorCell{.op = oneOf(kOps, field(json, "op")), .given = flag(field(json, "given"))};
        case CellKind::Equals:
            return EqualsCell{};
        }
        return Spacer{};
    }

    Equation equation(const QJsonValue &json)
    {
        const QList<int> cells = list(json, &Reader::number);
        Equation equation;
        if (check(cells.size() == static_cast<qsizetype>(equation.cells.size()))) {
            std::ranges::copy(cells, equation.cells.begin());
        }
        return equation;
    }

    Tile tile(const QJsonValue &json)
    {
        if (oneOf(kTileKinds, field(json, "kind")) == Tile::Kind::Number) {
            return Tile::fromNumber(number(field(json, "value")));
        }
        return Tile::fromOp(oneOf(kOps, field(json, "op")));
    }

    SessionState::Placement placement(const QJsonValue &json)
    {
        return {.cellIndex = number(field(json, "cell")), .tileIndex = number(field(json, "tile"))};
    }

    template<typename T>
    QList<T> list(const QJsonValue &json, T (Reader::*read)(const QJsonValue &))
    {
        QList<T> items;
        check(json.isArray());
        const QJsonArray array = json.toArray();
        for (const auto &item : array) {
            items.append((this->*read)(item));
        }
        return items;
    }

    template<typename E, std::size_t N>
    E oneOf(const Names<E, N> &names, const QJsonValue &json)
    {
        const QString text = json.toString();
        for (const auto &[entry, name] : names) {
            if (text == name) {
                return entry;
            }
        }
        check(false);
        return names.front().first;
    }

    int number(const QJsonValue &json)
    {
        // Anything that is not a whole number reads as the fallback, which is out of range.
        const qint64 value = json.toInteger(std::numeric_limits<qint64>::max());
        return check(std::in_range<int>(value)) ? static_cast<int>(value) : 0;
    }

    int count(const QJsonValue &json)
    {
        const int value = number(json);
        return check(value >= 0) ? value : 0;
    }

    bool flag(const QJsonValue &json)
    {
        check(json.isBool());
        return json.toBool();
    }

    bool check(bool ok)
    {
        m_failed = m_failed || !ok;
        return ok;
    }

    bool m_failed = false;
};
}

SessionStore::SessionStore(KSharedConfig::Ptr config)
    : m_config(std::move(config))
{
}

void SessionStore::save(const SessionState &state)
{
    KConfigGroup group = m_config->group(kGroup);
    // Also drops the entries of the older format.
    group.deleteGroup();
    group.writeEntry("Game", QString::fromUtf8(QJsonDocument(toJson(state)).toJson(QJsonDocument::Compact)));
    group.sync();
}

std::optional<SessionState> SessionStore::load()
{
    const KConfigGroup group = m_config->group(kGroup);
    if (!group.exists()) {
        return std::nullopt;
    }
    // A document that is not an object reads as an empty one, which is refused.
    const QJsonDocument json = QJsonDocument::fromJson(group.readEntry("Game", QString()).toUtf8());
    Reader in;
    SessionState state = in.state(json.object());
    if (in.failed()) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: it cannot be read";
    } else if (state.elapsedSeconds + Scoring::widePenalty(state.hints, state.errors) > std::numeric_limits<int>::max()) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: its counters overflow the score";
    } else if (!state.puzzle.isValid()) {
        qCWarning(KROSSMATH_LOG) << "Refusing a saved game: its puzzle is not valid";
    } else {
        return state;
    }
    clear();
    return std::nullopt;
}

void SessionStore::clear()
{
    m_config->deleteGroup(kGroup);
    m_config->sync();
}

}
