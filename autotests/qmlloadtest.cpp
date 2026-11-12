/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "boardfixture.h"
#include "boardtheme.h"
#include "keyrows.h"
#include "qmltesthelpers.h"
#include <KLocalizedQmlContext>
#include <QAccessible>
#include <QEasingCurve>
#include <QFont>
#include <QFontMetricsF>
#include <QJSValue>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTest>
#include <QTextOption>
#include <utility>

using namespace KrossMath;
using namespace KrossMathTest;

/// Fails with the QML errors when @p component did not load.
#define VERIFY_LOADED(component) QVERIFY2((component).isReady(), qPrintable((component).errorString()))

namespace
{
/// The drop area a cell takes its drags through.
QQuickItem *dropAreaOf(QObject *cell)
{
    return cell->findChild<QQuickItem *>(QStringLiteral("dropArea"));
}

QQuickItem *coverTextOf(QObject *cover)
{
    return cover->findChild<QQuickItem *>(QStringLiteral("coverText"));
}

QString coverLabel(QObject *cover)
{
    QObject *text = coverTextOf(cover);
    return text ? text->property("text").toString() : QString();
}

/// The label on a cell's or a tile's face.
QQuickItem *labelOf(QObject *delegate)
{
    return faceOf(delegate)->findChild<QQuickItem *>(QStringLiteral("label"));
}

/// Every cell has one; only the wrong ones show it.
QQuickItem *errorCueOf(QObject *cell)
{
    return cell->findChild<QQuickItem *>(QStringLiteral("errorCue"));
}

/// The top and bottom of @p label's glyphs, in its parent's coordinates.
std::pair<qreal, qreal> inkRowsOf(QQuickItem *label)
{
    auto font = label->property("font").value<QFont>();
    font.setPixelSize(label->property("fontInfo").value<QJSValue>().property(QStringLiteral("pixelSize")).toInt());
    const QRectF glyphs = QFontMetricsF(font).tightBoundingRect(label->property("text").toString());
    const qreal baseline = label->y() + label->baselineOffset();
    return {baseline + glyphs.top(), baseline + glyphs.bottom()};
}

/// An attached property such as Accessible.name, read in the item's own QML context.
QVariant attachedOf(QObject *item, const QString &name)
{
    return QQmlProperty::read(item, name, qmlContext(item));
}

/// A host with a focusable item of its own beside the board.
constexpr char hostWithASibling[] =
    "import QtQuick\n"
    "import org.kde.krossmath.board\n"
    "FocusScope {\n"
    "    id: host\n"
    "    width: 400; height: 400\n"
    "    required property BoardController controller\n"
    "    required property BoardTheme theme\n"
    "    property alias siblingHasFocus: sibling.focus\n"
    "    Item { id: sibling }\n"
    "    BoardScreen { id: board; anchors.fill: parent; controller: host.controller; theme: host.theme }\n"
    "}\n";
}

class QmlLoadTest : public QObject
{
    Q_OBJECT

    /// A live game behind a real BoardScreen, big enough for the delegates to have a size.
    struct Fixture : BoardFixture {
        BoardTheme theme;
        QQmlEngine engine;
        QQmlComponent component;
        std::unique_ptr<QObject> screen;

        explicit Fixture(Puzzle puzzle = grid(),
                         const QByteArray &host = QByteArrayLiteral("import org.kde.krossmath.board\nBoardScreen { width: 400; height: 400 }"))
            : BoardFixture(std::move(puzzle))
            , component(&engine)
        {
            // Its own engine, so it needs its own i18n context.
            KLocalization::setupLocalizedContext(&engine);
            component.setData(host, QUrl());
            screen.reset(component.createWithInitialProperties({
                {QStringLiteral("controller"), QVariant::fromValue(&controller)},
                {QStringLiteral("theme"), QVariant::fromValue(&theme)},
            }));
        }

        [[nodiscard]] QQuickItem *boardView() const
        {
            return screen->findChild<QQuickItem *>(QStringLiteral("boardView"));
        }
        [[nodiscard]] QQuickItem *tilePool() const
        {
            return screen->findChild<QQuickItem *>(QStringLiteral("tilePool"));
        }
        [[nodiscard]] QList<QQuickItem *> cells() const
        {
            return cellsIn(screen.get());
        }
        [[nodiscard]] QList<QQuickItem *> tiles() const
        {
            return tilesIn(screen.get());
        }
    };

    static void assertLoads(const char *type)
    {
        BoardController controller;
        BoardTheme theme;
        QQmlEngine engine;
        KLocalization::setupLocalizedContext(&engine);
        QQmlComponent component(&engine);
        component.setData(QByteArrayLiteral("import org.kde.krossmath.board\n") + type + QByteArrayLiteral(" {}"), QUrl());
        const QVariantMap initial{{QStringLiteral("theme"), QVariant::fromValue(&theme)}, {QStringLiteral("controller"), QVariant::fromValue(&controller)}};
        std::unique_ptr<QObject> object(component.createWithInitialProperties(initial));
        VERIFY_LOADED(component);
        QVERIFY(object != nullptr);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }
    void init()
    {
        // A throwing binding only shows as a warning.
        QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:/qt/qml/org/kde/krossmath/board/")));
    }
    // BoardTheme is not listed: it is uncreatable.
    void everyViewInstantiates()
    {
        assertLoads("BoardView");
        assertLoads("TilePool");
        assertLoads("BoardScreen");
    }

    void theBoardDrawsOneDelegatePerCell()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        QCOMPARE(cells[0]->property("text").toString(), QStringLiteral("12"));
        QCOMPARE(cells[1]->property("text").toString(), QStringLiteral("+"));
        QCOMPARE(cells[2]->property("text").toString(), QString());
        QCOMPARE(cells[3]->property("text").toString(), QStringLiteral("="));
        QCOMPARE(cells[4]->property("text").toString(), QStringLiteral("15"));
        // Only the two blanks are not given.
        QCOMPARE(cells[2]->property("given").toBool(), false);
        QCOMPARE(cells[10]->property("given").toBool(), false);
        QCOMPARE(cells[0]->property("given").toBool(), true);
        // Spacers count as given too, and draw nothing.
        QCOMPARE(cells[6]->property("spacer").toBool(), true);
        QCOMPARE(cells[2]->property("spacer").toBool(), false);
        QObject *spacerFace = faceOf(cells[6]);
        QVERIFY(spacerFace);
        QCOMPARE(spacerFace->property("visible").toBool(), false);
        QCOMPARE(faceOf(cells[2])->property("visible").toBool(), true);
        QCOMPARE(cells[1]->property("symbol").toBool(), true);
        QCOMPARE(f.controller.currentCell(), 2);
        QCOMPARE(cells[2]->property("current").toBool(), true);
        QCOMPARE(cells[10]->property("current").toBool(), false);
        QCOMPARE(cells[2]->property("description").toString(), cellDescription(f.controller, 2));
        QVERIFY(!cells[2]->property("description").toString().isEmpty());
    }

    void thePoolDrawsOneDelegatePerTile()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(tiles.count(), 4);
        QCOMPARE(tiles[0]->property("text").toString(), QStringLiteral("3"));
        QCOMPARE(tiles[3]->property("text").toString(), QStringLiteral("12"));
        QCOMPARE(tiles[0]->property("used").toBool(), false);
        QCOMPARE(tiles[0]->property("selected").toBool(), false);
        QCOMPARE(tiles[0]->property("description").toString(), tileDescription(f.controller, 0));
        QVERIFY(!tiles[0]->property("description").toString().isEmpty());
    }

    void theTileFaceMarksSelectionAndUse()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(tiles.count(), 4);
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::cyan));

        QObject *border = borderOf(faceOf(tiles[0]));
        QVERIFY(border);
        QCOMPARE(border->property("width").toReal(), 0.0);
        QCOMPARE(tiles[0]->property("opacity").toReal(), 1.0);

        f.controller.selectTile(0);
        QCOMPARE(tiles[0]->property("selected").toBool(), true);
        QVERIFY(!f.controller.keyboardEngaged());
        QVERIFY2(border->property("width").toReal() >= 2, "the selected tile must be outlined");
        QCOMPARE(border->property("color").value<QColor>(), QColor(Qt::cyan));
        QCOMPARE(borderOf(faceOf(tiles[1]))->property("width").toReal(), 0.0);

        QVERIFY(f.controller.activateCell(2)); // uses the selected tile
        QCOMPARE(tiles[0]->property("used").toBool(), true);
        // Well below full opacity, so the fade can be seen.
        QVERIFY2(tiles[0]->property("opacity").toReal() <= 0.6, "a used tile must be faded");
        QCOMPARE(border->property("width").toReal(), 0.0);
    }

    void placingATileRedrawsBothViews()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(cells.count(), 25);
        QCOMPARE(tiles.count(), 4);

        f.controller.selectTile(0);
        QCOMPARE(tiles[0]->property("selected").toBool(), true);

        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("text").toString(), QStringLiteral("3"));
        QCOMPARE(tiles[0]->property("used").toBool(), true);
        QCOMPARE(tiles[0]->property("selected").toBool(), false);
        QCOMPARE(cells[2]->property("description").toString(), cellDescription(f.controller, 2));
        QCOMPARE(tiles[0]->property("description").toString(), tileDescription(f.controller, 0));
    }

    void theInjectedThemeReachesTheViews()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        f.theme.setCellColor(QColor(Qt::red));
        f.theme.setGivenColor(QColor(Qt::blue));
        f.theme.setTileColor(QColor(Qt::green));

        QCOMPARE(faceOf(cells[2])->property("color").value<QColor>(), QColor(Qt::red));
        QCOMPARE(faceOf(cells[0])->property("color").value<QColor>(), QColor(Qt::blue));
        QCOMPARE(faceOf(f.tiles().at(0))->property("color").value<QColor>(), QColor(Qt::green));
    }

    // Checked on one cell; every label is sized the same way.
    void theFontScaleReachesTheRenderedText()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QQuickItem *cellText = labelOf(cells[0]);
        QVERIFY2(cellText, "cell 0 must show its digit");
        const int atDefault = cellText->property("font").value<QFont>().pixelSize();
        QVERIFY2(atDefault >= 12, "the default size must already be readable");

        f.theme.setFontScale(2.0);
        const int atDoubled = cellText->property("font").value<QFont>().pixelSize();
        QVERIFY2(atDoubled > atDefault, "a doubled font scale must render bigger text");
    }

    // The tile size floor is 32 px at scale 1.
    void theSizeFloorsFollowTheFontScale()
    {
        Fixture f(grid(), QByteArrayLiteral("import org.kde.krossmath.board\nBoardScreen { width: 100; height: 100 }"));
        VERIFY_LOADED(f.component);
        QVERIFY(f.tilePool());
        QCOMPARE(f.theme.fontScale(), 1.0);
        QCOMPARE(f.tilePool()->property("tileSize").toReal(), 32.0); // 10 % of 100 px is below the floor
        f.theme.setFontScale(2.0);
        QCOMPARE(f.tilePool()->property("tileSize").toReal(), 64.0);
    }

    void theLabelsFitTheirFacesAtALargeFont()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QQuickItem *twoDigits = labelOf(f.cells().at(0));
        QQuickItem *oneDigit = labelOf(f.tiles().at(0));
        QVERIFY(twoDigits);
        QVERIFY(oneDigit);

        f.theme.setFontScale(3.0);
        for (QQuickItem *label : {twoDigits, oneDigit}) {
            const qreal wide = label->property("contentWidth").toReal();
            const qreal face = label->parentItem()->width();
            QVERIFY2(wide <= face,
                     qPrintable(QStringLiteral("\"%1\" is %2 px wide on a %3 px face").arg(label->property("text").toString()).arg(wide).arg(face)));
        }

        const auto fitted = [](QQuickItem *label) {
            return label->property("fontInfo").value<QJSValue>().property(QStringLiteral("pixelSize")).toInt();
        };
        const auto requested = [](QQuickItem *label) {
            return label->property("font").value<QFont>().pixelSize();
        };
        // Worked out here, not read back, so a cap that shrinks too early shows.
        const auto unshrunk = [](QQuickItem *label, qreal scale) {
            const qreal share = label->property("text").toString().size() > 1 ? 0.42 : 0.52;
            return qRound(label->parentItem()->height() * share * scale);
        };
        for (const qreal scale : {1.5, 2.0}) {
            f.theme.setFontScale(scale);
            for (QQuickItem *label : {twoDigits, oneDigit}) {
                QCOMPARE(requested(label), unshrunk(label, scale));
            }
        }
        f.theme.setFontScale(1.5);
        QCOMPARE(fitted(twoDigits), requested(twoDigits));
        QCOMPARE(fitted(oneDigit), requested(oneDigit));
    }

    // A digit is narrow enough to always fit the width, so check its height.
    void theDigitsStayInsideTheirFacesAtAHugeFont()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QQuickItem *given = labelOf(f.cells().at(20));
        QQuickItem *tile = labelOf(f.tiles().at(0));
        // A placed tile is drawn in the regular weight.
        f.controller.selectTile(1);
        QVERIFY(f.controller.activateCell(10));
        QQuickItem *placed = labelOf(f.cells().at(10));
        QVERIFY(given);
        QVERIFY(tile);
        QVERIFY(placed);
        QVERIFY(!placed->property("font").value<QFont>().bold());

        for (const qreal scale : {3.0, 4.0}) {
            f.theme.setFontScale(scale);
            for (QQuickItem *label : {given, tile, placed}) {
                const auto [top, bottom] = inkRowsOf(label);
                const qreal face = label->parentItem()->height();
                // Shrunk only as far as needed.
                QVERIFY(bottom - top >= 0.85 * label->height());
                QVERIFY2(top >= 0 && bottom <= face,
                         qPrintable(QStringLiteral("\"%1\" at scale %2 is inked from %3 to %4 px on a %5 px face")
                                        .arg(label->property("text").toString())
                                        .arg(scale)
                                        .arg(top)
                                        .arg(bottom)
                                        .arg(face)));
            }
        }
    }

    void theErrorMarkKeepsToItsCornerAtAHugeFont()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        f.controller.selectTile(2); // the decoy 1
        QVERIFY(f.controller.activateCell(2)); // wrong for a cell wanting 3
        QQuickItem *mark = errorCueOf(f.cells().at(2));
        QVERIFY(mark);
        QVERIFY(mark->isVisible());
        const qreal face = mark->parentItem()->height();

        // Worked out here, so a cap that shrinks too early shows.
        f.theme.setFontScale(1.5);
        QCOMPARE(mark->property("font").value<QFont>().pixelSize(), qRound(face * 0.28 * 1.5));

        for (const qreal scale : {3.0, 4.0}) {
            f.theme.setFontScale(scale);
            const auto [top, bottom] = inkRowsOf(mark);
            // Shrunk only as far as needed.
            QVERIFY(bottom >= mark->y() + 0.9 * mark->height());
            QVERIFY2(top >= mark->y() && bottom <= mark->y() + mark->height(),
                     qPrintable(QStringLiteral("\"!\" at scale %1 is inked from %2 to %3 px in a box from %4 to %5 px")
                                    .arg(scale)
                                    .arg(top)
                                    .arg(bottom)
                                    .arg(mark->y())
                                    .arg(mark->y() + mark->height())));
        }
    }

    void theSurfacesAreNamedAndTheSpacersAreIgnored()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QCOMPARE(attachedOf(f.boardView(), QStringLiteral("Accessible.name")).toString(), QStringLiteral("Puzzle board"));
        QCOMPARE(attachedOf(f.tilePool(), QStringLiteral("Accessible.name")).toString(), QStringLiteral("Tile pool"));
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(QAccessible::queryAccessibleInterface(f.boardView())->role(), QAccessible::Grouping);
        QCOMPARE(QAccessible::queryAccessibleInterface(cells[2])->role(), QAccessible::Button);
        QCOMPARE(QAccessible::queryAccessibleInterface(cells[0])->role(), QAccessible::StaticText);
        QCOMPARE(attachedOf(cells[6], QStringLiteral("Accessible.ignored")).toBool(), true);
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.ignored")).toBool(), false);
        QCOMPARE(attachedOf(cells[0], QStringLiteral("Accessible.ignored")).toBool(), false);
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.focusable")).toBool(), true);
        QCOMPARE(attachedOf(cells[6], QStringLiteral("Accessible.focusable")).toBool(), false);
        QCOMPARE(attachedOf(f.tiles().at(0), QStringLiteral("Accessible.focusable")).toBool(), true);
        f.session.hint(2);
        f.controller.moveCurrentCell(BoardController::Direction::Down); // cell 10
        f.session.hint(10); // won: nothing on the board is playable
        QCOMPARE(attachedOf(cells[10], QStringLiteral("Accessible.focusable")).toBool(), false);
        QCOMPARE(attachedOf(cells[10], QStringLiteral("Accessible.focused")).toBool(), false);
    }

    // Literal sentences, not recomputed through the model.
    void theAccessibleNamesAreTheseSentences()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        const QList<QQuickItem *> tiles = f.tiles();
        const auto nameOf = [](QObject *delegate) {
            return attachedOf(delegate, QStringLiteral("Accessible.name")).toString();
        };
        QCOMPARE(nameOf(cells[0]), QStringLiteral("12, row 1, column 1"));
        QCOMPARE(nameOf(cells[1]), QStringLiteral("plus, row 1, column 2"));
        QCOMPARE(nameOf(cells[2]), QStringLiteral("Empty cell, row 1, column 3"));
        QCOMPARE(nameOf(cells[3]), QStringLiteral("=, row 1, column 4"));
        QCOMPARE(nameOf(cells[10]), QStringLiteral("Empty cell, row 3, column 1"));
        QCOMPARE(nameOf(tiles[0]), QStringLiteral("Tile 3, 1 of 4"));
        QCOMPARE(nameOf(tiles[3]), QStringLiteral("Tile 12, 4 of 4"));

        f.controller.selectTile(2); // the decoy 1
        QCOMPARE(nameOf(tiles[2]), QStringLiteral("Tile 1, selected, 3 of 4"));
        QVERIFY(f.controller.activateCell(2)); // wrong for a cell wanting 3
        QCOMPARE(nameOf(cells[2]), QStringLiteral("1, wrong, row 1, column 3"));
        QCOMPARE(nameOf(tiles[2]), QStringLiteral("Tile 1, used, 3 of 4"));
        QVERIFY(f.controller.activateCell(2)); // nothing selected: the tile comes back
        QCOMPARE(nameOf(cells[2]), QStringLiteral("Empty cell, row 1, column 3"));
        QCOMPARE(nameOf(tiles[2]), QStringLiteral("Tile 1, 3 of 4"));
        f.controller.selectTile(2);
        QCOMPARE(nameOf(tiles[2]), QStringLiteral("Tile 1, selected, 3 of 4"));
        f.controller.selectTile(0); // a new selection leaves the old one plain
        QCOMPARE(nameOf(tiles[2]), QStringLiteral("Tile 1, 3 of 4"));
        QCOMPARE(nameOf(tiles[0]), QStringLiteral("Tile 3, selected, 1 of 4"));
        f.controller.selectTile(0); // the selected tile again: nothing is selected
        QCOMPARE(nameOf(tiles[0]), QStringLiteral("Tile 3, 1 of 4"));
        f.controller.selectTile(0);
        QCOMPARE(nameOf(tiles[0]), QStringLiteral("Tile 3, selected, 1 of 4"));
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(nameOf(cells[2]), QStringLiteral("3, placed, row 1, column 3"));
        QCOMPARE(nameOf(tiles[0]), QStringLiteral("Tile 3, used, 1 of 4"));
        f.controller.moveCurrentCell(BoardController::Direction::Down); // cell 10
        f.controller.typeDigit(1); // a prefix of 12: it waits
        QCOMPARE(nameOf(cells[10]), QStringLiteral("Empty cell, row 3, column 1, typing 1"));
        QVERIFY(!f.controller.clearCurrentCell()); // Backspace eats the digit
        QCOMPARE(nameOf(cells[10]), QStringLiteral("Empty cell, row 3, column 1"));
    }

    void twoEqualTilesHaveDifferentNames()
    {
        Puzzle twoThrees = grid();
        twoThrees.pool.append(Tile::fromNumber(3));
        Fixture f(twoThrees);
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> tiles = f.tiles();
        const QString first = attachedOf(tiles[0], QStringLiteral("Accessible.name")).toString();
        const QString last = attachedOf(tiles[4], QStringLiteral("Accessible.name")).toString();
        QCOMPARE(first, QStringLiteral("Tile 3, 1 of 5"));
        QCOMPARE(last, QStringLiteral("Tile 3, 5 of 5"));
    }

    void aTypedDigitShowsInTheCurrentCellAndItsName()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        const QList<QQuickItem *> cells = f.cells();

        QKeyEvent one(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &one);
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        QCOMPARE(cells[2]->property("pendingEntry").toString(), QStringLiteral("1"));
        QCOMPARE(cells[10]->property("pendingEntry").toString(), QString());
        QQuickItem *label = labelOf(cells[2]);
        QCOMPARE(label->property("text").toString(), QStringLiteral("1"));
        QVERIFY2(label->property("opacity").toReal() < 1.0, "a pending digit is dimmed");
        QCOMPARE(cells[2]->property("text").toString(), QString()); // the model has nothing
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.name")).toString(), QStringLiteral("Empty cell, row 1, column 3, typing 1"));

        QKeyEvent backspace(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &backspace);
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(label->property("text").toString(), QString());
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.name")).toString(), QStringLiteral("Empty cell, row 1, column 3"));
    }
    void aTypedDigitOverAFilledCellNeverReplacesTheTile()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        const QList<QQuickItem *> cells = f.cells();
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("text").toString(), QStringLiteral("3"));

        QKeyEvent one(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &one);
        QCOMPARE(cells[2]->property("pendingEntry").toString(), QStringLiteral("1"));
        QCOMPARE(cells[2]->property("shownText").toString(), QStringLiteral("1"));
        QCOMPARE(cells[2]->property("text").toString(), QStringLiteral("3"));
        QKeyEvent backspace(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &backspace); // takes the digit, not the tile
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(cells[2]->property("shownText").toString(), QStringLiteral("3"));
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3);

        QCoreApplication::sendEvent(f.boardView(), &one);
        QCOMPARE(cells[2]->property("shownText").toString(), QStringLiteral("1"));
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &enter);
        QCOMPARE(f.session.position().placedAt(2)->tile.number, 3); // refused: the cell is answered
        QCOMPARE(cells[2]->property("shownText").toString(), QStringLiteral("3"));
        QCOMPARE(f.controller.digitBuffer(), QString());
    }
    void aClickOrADropEndsTheNumberBeingTyped()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();

        f.controller.typeDigit(1); // a prefix of 12: it waits
        QCOMPARE(f.controller.digitBuffer(), QStringLiteral("1"));
        f.controller.selectTile(0); // the 3
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(cells[2]->property("shownText").toString(), QStringLiteral("3"));
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.name")).toString(), QStringLiteral("3, placed, row 1, column 3"));

        f.controller.typeDigit(1);
        QVERIFY(!f.controller.activateCell(10)); // an empty cell: the click only moves there
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(attachedOf(cells[10], QStringLiteral("Accessible.name")).toString(), QStringLiteral("Empty cell, row 3, column 1"));
        f.controller.typeDigit(2); // "2" alone names no tile; "12" would
        QVERIFY(!f.session.position().placedAt(10));

        f.controller.typeDigit(1);
        QVERIFY(f.controller.dropTile(10, 1)); // the 4
        QCOMPARE(f.controller.digitBuffer(), QString());
        QCOMPARE(cells[10]->property("shownText").toString(), QStringLiteral("4"));
    }

    void aSolvedBoardOffersNoClick()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QObject *blankArea = mouseAreaOf(f.cells().at(2));
        QQuickItem *decoy = f.tiles().at(2); // the 1, which no blank takes
        QVERIFY(blankArea);
        QVERIFY(blankArea->property("enabled").toBool());
        QVERIFY(decoy->isEnabled());

        f.session.hint(2);
        f.session.hint(10);
        QCOMPARE(f.session.state(), GameSession::State::Won);
        QVERIFY(!blankArea->property("enabled").toBool());
        QVERIFY(!decoy->isEnabled());
    }

    // Delegates never hold focus, so screen readers rely on the attached state.
    void theKeyboardCursorReachesTheAccessibleAttachedObject()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);

        QCOMPARE(f.controller.currentCell(), 2);
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.focused")).toBool(), true);
        QCOMPARE(attachedOf(cells[10], QStringLiteral("Accessible.focused")).toBool(), false);
        QCOMPARE(attachedOf(f.tiles().at(0), QStringLiteral("Accessible.focused")).toBool(), false);

        // Tab moves the screen reader's cursor along with the keyboard.
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QCOMPARE(f.controller.selectedTile(), 0);
        QCOMPARE(attachedOf(f.tiles().at(0), QStringLiteral("Accessible.focused")).toBool(), true);
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.focused")).toBool(), false);

        f.controller.setFocusArea(BoardController::FocusArea::Board);
        QCOMPARE(attachedOf(f.tiles().at(0), QStringLiteral("Accessible.focused")).toBool(), false);
        QCOMPARE(attachedOf(cells[2], QStringLiteral("Accessible.focused")).toBool(), true);
        // A used tile cannot be focused.
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.tiles().at(0)->property("used").toBool(), true);
        QVERIFY(!QAccessible::queryAccessibleInterface(f.tiles().at(0))->state().focusable);
    }

    void theCellBorderMarksTheFocusAndErrors()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        // Three distinct colours, so a border painted from the wrong one shows.
        f.theme.setCellColor(QColor(Qt::yellow));
        f.theme.setErrorColor(QColor(Qt::magenta));
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::cyan));
        // The faint ring for pointer use is tested separately.
        f.controller.noteKeyboardUse();

        QCOMPARE(f.controller.currentCell(), 2);
        QObject *focusBorder = borderOf(faceOf(cells[2]));
        QVERIFY(focusBorder);
        QVERIFY2(focusBorder->property("width").toReal() >= 2, "the focused cell must draw a focus ring");
        QCOMPARE(focusBorder->property("color").value<QColor>(), QColor(Qt::cyan));

        // A wrong tile under the focus keeps the ring.
        f.controller.selectTile(1); // the 4, which belongs at cell 10, not here
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("error").toBool(), true);
        QCOMPARE(cells[2]->property("current").toBool(), true);
        QVERIFY2(borderOf(faceOf(cells[2]))->property("width").toReal() >= 2, "a wrong cell under the focus must still draw the focus ring");
        // And still shows the error colour.
        QCOMPARE(borderOf(faceOf(cells[2]))->property("color").value<QColor>(), QColor(Qt::magenta));

        // With the focus moved off, the wrong cell keeps its border.
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 10);
        QCOMPARE(cells[2]->property("error").toBool(), true);
        QCOMPARE(cells[2]->property("current").toBool(), false);
        QObject *wrongBorder = borderOf(faceOf(cells[2]));
        QVERIFY(wrongBorder);
        QVERIFY2(wrongBorder->property("width").toReal() > 0, "an unfocused wrong cell must still draw its error border");
        QCOMPARE(wrongBorder->property("color").value<QColor>(), QColor(Qt::magenta));

        // The right tile, unfocused, needs no border.
        QVERIFY(f.controller.activateCell(2)); // nothing selected, so this empties it
        f.controller.selectTile(0); // the 3, which does belong at cell 2
        QVERIFY(f.controller.activateCell(2));
        f.controller.moveCurrentCell(BoardController::Direction::Down);
        QCOMPARE(f.controller.currentCell(), 10);
        QCOMPARE(cells[2]->property("current").toBool(), false);
        QCOMPARE(cells[2]->property("error").toBool(), false);
        QCOMPARE(cells[2]->property("text").toString(), QStringLiteral("3"));
        QCOMPARE(borderOf(faceOf(cells[2]))->property("width").toReal(), 0.0);
    }

    void aWrongTileGetsTheShapeCue()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        // A blank is filled with cellColor, so the cue must use another colour.
        f.theme.setCellColor(QColor(Qt::yellow));
        f.theme.setErrorColor(QColor(Qt::magenta));
        f.controller.selectTile(1); // the 4, which belongs at cell 10, not here
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("error").toBool(), true);
        QCOMPARE(cells[10]->property("error").toBool(), false);

        QObject *cue = errorCueOf(cells[2]);
        QVERIFY2(cue, "a wrong cell must carry a cue that is not a color");
        QVERIFY2(cue->property("visible").toBool(), "a wrong cell must carry a visible cue that is not a color");
        QCOMPARE(cue->property("color").value<QColor>(), QColor(Qt::magenta));
        // The cue on a correct cell stays hidden.
        QObject *quietCue = errorCueOf(cells[10]);
        QVERIFY2(quietCue, "every cell must carry the cue");
        QVERIFY2(!quietCue->property("visible").toBool(), "a correct cell must hide the cue");
    }

    void pausingHidesTheBoardBehindTheCover()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        QVERIFY(f.tilePool());
        QObject *cover = coverOf(f.screen.get());
        QVERIFY(cover);
        // The cover is filled with the background, so the label needs another colour.
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.window"), QColor(Qt::yellow));
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.windowText"), QColor(Qt::magenta));
        QCOMPARE(f.screen->property("paused").toBool(), false);
        QCOMPARE(f.boardView()->property("visible").toBool(), true);
        QCOMPARE(f.tilePool()->property("visible").toBool(), true);
        QCOMPARE(cover->property("visible").toBool(), false);

        f.session.togglePause();
        QCOMPARE(f.screen->property("paused").toBool(), true);
        QCOMPARE(f.boardView()->property("visible").toBool(), false);
        QCOMPARE(f.tilePool()->property("visible").toBool(), false);
        QCOMPARE(cover->property("visible").toBool(), true);
        QCOMPARE(coverLabel(cover), QStringLiteral("Paused"));
        // The label must be visible: its own colour, a size, and a cover with geometry.
        QObject *coverText = coverTextOf(cover);
        QVERIFY(coverText);
        QCOMPARE(coverText->property("color").value<QColor>(), QColor(Qt::magenta));
        // 12 px is the readable minimum.
        QVERIFY2(coverText->property("font").value<QFont>().pixelSize() >= 12, "the pause label must be readable");
        QCOMPARE(cover->property("width").toReal(), f.screen->property("width").toReal());
        QCOMPARE(cover->property("height").toReal(), f.screen->property("height").toReal());

        f.session.togglePause();
        QCOMPARE(f.screen->property("paused").toBool(), false);
        QCOMPARE(f.boardView()->property("visible").toBool(), true);
        QCOMPARE(f.tilePool()->property("visible").toBool(), true);
        QCOMPARE(cover->property("visible").toBool(), false);
    }

    // Text on the window background uses the window's text colour.
    void everyLabelTakesTheTextColourOfItsSurface()
    {
        Puzzle withOperator = grid();
        withOperator.grid[1] = OperatorCell{.op = Op::Add, .given = false};
        withOperator.pool.append(Tile::fromOp(Op::Add));
        Fixture f(withOperator);
        VERIFY_LOADED(f.component);
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.text"), QColor(Qt::magenta));
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.windowText"), QColor(Qt::darkGreen));
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.buttonText"), QColor(Qt::darkBlue));
        const auto colourOf = [](QQuickItem *cell) {
            return labelOf(cell)->property("color").value<QColor>();
        };

        QObject *cover = coverOf(f.screen.get());
        QVERIFY(cover);
        QCOMPARE(coverTextOf(cover)->property("color").value<QColor>(), QColor(Qt::darkGreen));
        QVERIFY(f.controller.dropTile(1, 4)); // the + into its operator blank
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(colourOf(cells[1]), QColor(Qt::magenta));
        QCOMPARE(colourOf(cells[5]), QColor(Qt::darkGreen)); // a given operator
        QCOMPARE(colourOf(cells[0]), QColor(Qt::magenta)); // a given number
        QCOMPARE(colourOf(f.tiles().at(0)), QColor(Qt::darkBlue));
        QCOMPARE(colourOf(f.tiles().at(4)), QColor(Qt::darkBlue)); // a used tile only fades
    }

    // The canned provider answers inside newGame(), so read the cover from inside the call.
    void generatingShowsTheCover()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QObject *cover = coverOf(f.screen.get());
        QVERIFY(cover);
        QCOMPARE(cover->property("visible").toBool(), false);

        bool sawGenerating = false;
        bool coverShown = false;
        QString label;
        connect(&f.session, &GameSession::stateChanged, &f.session, [&] {
            if (f.session.state() != GameSession::State::Generating) {
                return;
            }
            sawGenerating = true;
            coverShown = cover->property("visible").toBool();
            label = coverLabel(cover);
        });
        f.session.newGame(Difficulty::Medium);

        QVERIFY(sawGenerating);
        QVERIFY2(coverShown, "the cover must show while generating");
        QCOMPARE(label, QStringLiteral("Generating a puzzle…"));
        QCOMPARE(f.screen->property("generating").toBool(), false);
        QCOMPARE(cover->property("visible").toBool(), false);
    }

    void theCoverNamesWhyTheBoardIsHidden()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QObject *cover = coverOf(f.screen.get());
        QVERIFY(cover);

        f.session.togglePause();
        const QString pausedName = attachedOf(cover, QStringLiteral("Accessible.name")).toString();
        QVERIFY2(!pausedName.isEmpty(), "the paused cover needs a name");
        f.session.togglePause();

        bool sawGenerating = false;
        QString generatingName;
        connect(&f.session, &GameSession::stateChanged, &f.session, [&] {
            if (f.session.state() != GameSession::State::Generating) {
                return;
            }
            sawGenerating = true;
            generatingName = attachedOf(cover, QStringLiteral("Accessible.name")).toString();
        });
        f.session.newGame(Difficulty::Medium);
        QVERIFY(sawGenerating);
        QVERIFY2(!generatingName.isEmpty(), "the generating cover needs a name");
        QVERIFY2(pausedName != generatingName, "pause and generation need different names");
    }

    void theCoverTextWrapsInsideTheCover()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QObject *cover = coverOf(f.screen.get());
        QVERIFY(cover);
        QObject *text = coverTextOf(cover);
        QVERIFY(text);
        QCOMPARE(text->property("wrapMode").toInt(), static_cast<int>(QTextOption::WordWrap));
        QCOMPARE(text->property("horizontalAlignment").toInt(), static_cast<int>(Qt::AlignHCenter));
        QVERIFY(text->property("width").toReal() > 0);
        QVERIFY(text->property("width").toReal() <= cover->property("width").toReal());
    }

    void resumingHandsTheKeyboardBackToWhereItWas()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        QVERIFY(f.tilePool());
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &tab);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);

        f.session.togglePause();
        f.session.togglePause();
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(f.tilePool()->property("focus").toBool(), true);
        QCOMPARE(f.boardView()->property("focus").toBool(), false);
        // And the pool still answers its keys.
        QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
        QCoreApplication::sendEvent(f.tilePool(), &right);
        QCOMPARE(f.controller.selectedTile(), 1);
    }

    void clickingABlankReachesTheController()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        f.controller.selectTile(0);
        QMetaObject::invokeMethod(cells[10], "activated", Q_ARG(bool, true));
        QCOMPARE(f.cells().at(10)->property("text").toString(), QStringLiteral("3"));
        QCOMPARE(f.controller.currentCell(), 10);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(f.boardView()->property("focus").toBool(), true);
        QCOMPARE(f.tilePool()->property("focus").toBool(), false);
    }

    // No binding fetches the keyboard back, since the area never changed.
    void clickingABlankFetchesTheKeyboardFromASibling()
    {
        Fixture f(grid(), hostWithASibling);
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);
        QCOMPARE(f.boardView()->property("focus").toBool(), true);

        QVERIFY(f.screen->setProperty("siblingHasFocus", true)); // the host takes the keyboard
        QCOMPARE(f.boardView()->property("focus").toBool(), false);
        // The area was already Board, so only forcing the focus helps here.
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);

        QMetaObject::invokeMethod(cells[10], "activated", Q_ARG(bool, true));
        QCOMPARE(f.boardView()->property("focus").toBool(), true);
        QCOMPARE(f.screen->property("siblingHasFocus").toBool(), false);
        QCOMPARE(f.controller.currentCell(), 10);
    }

    void clickingTheBoardTakesTheKeyboardBackFromThePool()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        QVERIFY(f.tilePool());
        QKeyEvent toPool(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &toPool);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(f.tilePool()->property("focus").toBool(), true);

        QMetaObject::invokeMethod(f.cells().at(10), "activated", Q_ARG(bool, true));
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        QCOMPARE(f.boardView()->property("focus").toBool(), true);
        QCOMPARE(f.tilePool()->property("focus").toBool(), false);

        QKeyEvent again(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &again);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QCOMPARE(f.tilePool()->property("focus").toBool(), true);
        QCOMPARE(f.boardView()->property("focus").toBool(), false);
        // And the pool works once there.
        QCOMPARE(f.controller.selectedTile(), 1);
        QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
        QCoreApplication::sendEvent(f.tilePool(), &right);
        QCOMPARE(f.controller.selectedTile(), 2);
    }

    // Other slots call the delegate's signal directly; this checks the mouse area.
    void theCellsTakeClicksThroughAMouseArea()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells.count(), 25);

        QObject *blankArea = mouseAreaOf(cells[2]);
        QVERIFY(blankArea);
        QCOMPARE(blankArea->property("enabled").toBool(), true);
        QCOMPARE(blankArea->property("width").toReal(), cells[2]->property("width").toReal());
        QCOMPARE(blankArea->property("height").toReal(), cells[2]->property("height").toReal());
        // A given, a spacer and an equals sign take no clicks.
        QCOMPARE(mouseAreaOf(cells[0])->property("enabled").toBool(), false);
        QCOMPARE(mouseAreaOf(cells[6])->property("enabled").toBool(), false);
        QCOMPARE(mouseAreaOf(cells[3])->property("enabled").toBool(), false);
    }

    void clickingATileSelectsItThroughTheController()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(tiles.count(), 4);
        QMetaObject::invokeMethod(tiles[2], "activated", Q_ARG(bool, true));
        QCOMPARE(f.controller.selectedTile(), 2);
        QCOMPARE(tiles[2]->property("selected").toBool(), true);
    }

    void aPoolTileAnswersTheAccessiblePressAction()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(f.controller.selectedTile(), -1);
        f.controller.noteKeyboardUse();

        QAccessibleInterface *free = QAccessible::queryAccessibleInterface(tiles[1]);
        QVERIFY(free && free->actionInterface());
        free->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(f.controller.selectedTile(), 1);
        QVERIFY2(f.controller.keyboardEngaged(), "a press action is not a click");

        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2)); // uses the 3 and deselects it
        QCOMPARE(f.controller.selectedTile(), -1);
        QAccessibleInterface *used = QAccessible::queryAccessibleInterface(tiles[0]);
        QVERIFY(used && used->actionInterface());
        used->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(f.controller.selectedTile(), -1);

        f.session.togglePause();
        free->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(f.controller.selectedTile(), -1);
    }

    void aBlankCellAnswersTheAccessiblePressAction()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        f.controller.selectTile(0);
        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QAccessibleInterface *given = QAccessible::queryAccessibleInterface(f.cells().at(0));
        QVERIFY(given && given->actionInterface());
        given->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);

        QAccessibleInterface *blank = QAccessible::queryAccessibleInterface(f.cells().at(10));
        QVERIFY(blank && blank->actionInterface());
        f.controller.noteKeyboardUse();
        blank->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(f.session.position().cellText(10), QStringLiteral("3"));
        QVERIFY2(f.controller.keyboardEngaged(), "a press action is not a click");
    }

    void theFocusRingGrowsOnlyWhileTheKeyboardIsDriving()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::magenta));
        f.theme.setCellColor(QColor(Qt::yellow));
        QObject *face = faceOf(f.cells().at(2));
        QVERIFY(face);
        QObject *border = borderOf(face);
        QVERIFY(border);
        QCOMPARE(f.controller.currentCell(), 2);

        // Not engaged: a faint hairline, a starting point for the arrows.
        QVERIFY(!f.controller.keyboardEngaged());
        QCOMPARE(border->property("width").toReal(), 1.0);
        const auto faint = border->property("color").value<QColor>();
        QCOMPARE(faint.rgb(), QColor(Qt::magenta).rgb()); // the focus hue…
        // 0.4 x 255, exactly.
        QCOMPARE(faint.alpha(), 102);
        QVERIFY(faint != QColor(Qt::yellow)); // …and never the plain cell colour

        f.controller.noteKeyboardUse();
        QVERIFY(border->property("width").toReal() >= 2.0);
        QCOMPARE(border->property("color").value<QColor>(), QColor(Qt::magenta));

        f.controller.notePointerUse();
        QCOMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(border->property("color").value<QColor>(), faint);

        // Other cells have no ring at all.
        QCOMPARE(borderOf(faceOf(f.cells().at(10)))->property("width").toReal(), 0.0);
    }

    void theBoardRingFadesWhileTheKeyboardIsInThePool()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::magenta));
        f.theme.setCellColor(QColor(Qt::yellow));
        QObject *border = borderOf(faceOf(f.cells().at(2)));
        QVERIFY(border);
        f.controller.noteKeyboardUse();
        QVERIFY(border->property("width").toReal() >= 2.0);

        f.controller.setFocusArea(BoardController::FocusArea::Pool);
        QVERIFY(f.controller.keyboardEngaged());
        QCOMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(border->property("color").value<QColor>().alpha(), 102);

        f.controller.setFocusArea(BoardController::FocusArea::Board);
        QVERIFY(border->property("width").toReal() >= 2.0);
        QCOMPARE(border->property("color").value<QColor>(), QColor(Qt::magenta));
    }

    void aWrongCellKeepsItsBorderWhicheverWayTheRingGoes()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        f.theme.setErrorColor(QColor(Qt::red));
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::magenta));
        f.controller.selectTile(2); // the decoy 1, wrong for a cell wanting 3
        QVERIFY(f.controller.activateCell(2));
        QObject *border = borderOf(faceOf(f.cells().at(2)));
        QVERIFY(border);

        QVERIFY(!f.controller.keyboardEngaged());
        QCOMPARE(border->property("width").toReal(), 1.0);
        QCOMPARE(border->property("color").value<QColor>(), QColor(Qt::red));

        f.controller.noteKeyboardUse();
        QVERIFY(border->property("width").toReal() >= 2.0);
        QCOMPARE(border->property("color").value<QColor>(), QColor(Qt::red));
    }

    // The tile's ring fades while the cell's is full, but keeps its width.
    void onlyOneRingIsFullAtATime_data()
    {
        QTest::addColumn<bool>("selectedFromThePool");
        QTest::addColumn<int>("thenKey");
        QTest::addColumn<bool>("cellRingFull");
        QTest::newRow("selected with the keyboard in the pool") << true << 0 << false;
        QTest::newRow("then Tab back to the board") << true << static_cast<int>(Qt::Key_Tab) << true;
        QTest::newRow("selected by a click") << false << 0 << false;
        // Backspace on an empty cell engages the keyboard and deselects nothing.
        QTest::newRow("selected by a click, then Backspace on the empty cell") << false << static_cast<int>(Qt::Key_Backspace) << true;
    }
    void onlyOneRingIsFullAtATime()
    {
        QFETCH(bool, selectedFromThePool);
        QFETCH(int, thenKey);
        QFETCH(bool, cellRingFull);

        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        QVERIFY(f.tilePool());
        QQmlProperty::write(f.screen.get(), QStringLiteral("palette.highlight"), QColor(Qt::magenta));
        f.theme.setCellColor(QColor(Qt::yellow));
        QCOMPARE(f.controller.currentCell(), 2);

        int selected = -1;
        if (selectedFromThePool) {
            QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
            QCoreApplication::sendEvent(f.boardView(), &tab);
            QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
            selected = 0; // arriving at the pool selects the first free tile
        } else {
            QMetaObject::invokeMethod(f.tiles().at(1), "activated", Q_ARG(bool, true));
            QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
            selected = 1;
        }
        if (thenKey != 0) {
            QQuickItem *keyboardView = f.controller.focusArea() == BoardController::FocusArea::Pool ? f.tilePool() : f.boardView();
            QKeyEvent key(QEvent::KeyPress, thenKey, Qt::NoModifier);
            QCoreApplication::sendEvent(keyboardView, &key);
            QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
        }
        QCOMPARE(f.controller.selectedTile(), selected);

        QObject *cellBorder = borderOf(faceOf(f.cells().at(2)));
        QObject *tileBorder = borderOf(faceOf(f.tiles().at(selected)));
        QVERIFY(cellBorder);
        QVERIFY(tileBorder);
        const auto cellColour = cellBorder->property("color").value<QColor>();
        const auto tileColour = tileBorder->property("color").value<QColor>();
        if (cellRingFull) {
            QVERIFY(cellBorder->property("width").toReal() >= 2.0);
            QCOMPARE(cellColour, QColor(Qt::magenta));
        } else {
            QCOMPARE(cellBorder->property("width").toReal(), 1.0);
            QCOMPARE(cellColour.alpha(), 102);
        }
        // Full width either way; only the fade differs.
        QVERIFY(tileBorder->property("width").toReal() >= 2.0);
        QCOMPARE(tileColour.rgb(), QColor(Qt::magenta).rgb());
        // 0.4 x 255, as for the cell.
        QCOMPARE(tileColour.alpha(), cellRingFull ? 102 : 255);
    }

    void clicksOnBlanksAndTilesNoteThePointer()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();

        f.controller.noteKeyboardUse();
        QMetaObject::invokeMethod(cells[10], "activated", Q_ARG(bool, true)); // a blank
        QVERIFY(!f.controller.keyboardEngaged());

        f.controller.noteKeyboardUse();
        QMetaObject::invokeMethod(f.tiles().at(1), "activated", Q_ARG(bool, true)); // a pool tile
        QVERIFY(!f.controller.keyboardEngaged());

        // Other cells have their MouseArea disabled.
    }

    void thePoolHandsTheKeyboardBackEvenWhenNothingIsPlaced_data()
    {
        QTest::addColumn<int>("commitKey");
        QTest::newRow("return") << static_cast<int>(Qt::Key_Return);
        QTest::newRow("enter") << static_cast<int>(Qt::Key_Enter);
    }
    void thePoolHandsTheKeyboardBackEvenWhenNothingIsPlaced()
    {
        QFETCH(int, commitKey);

        Fixture f;
        VERIFY_LOADED(f.component);
        // Answer cell 2, so later placements into it fail.
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(f.cells().at(2)->property("text").toString(), QStringLiteral("3"));

        // Enter on a cell that will not take the tile.
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &tab);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        const int selected = f.controller.selectedTile();
        QVERIFY(selected >= 0);
        QKeyEvent enter(QEvent::KeyPress, commitKey, Qt::NoModifier);
        QCoreApplication::sendEvent(f.tilePool(), &enter);
        QCOMPARE(f.controller.selectedTile(), selected); // nothing was placed…
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board); // …and it still came back

        // A digit that names no free tile.
        QKeyEvent back(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &back);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        QKeyEvent nine(QEvent::KeyPress, Qt::Key_9, Qt::NoModifier);
        QCoreApplication::sendEvent(f.tilePool(), &nine);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
    }
    void aClickThatPlacesNothingStillTakesTheKeyboard()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2)); // cell 2 is answered
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(f.boardView(), &tab);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Pool);
        const int selected = f.controller.selectedTile();
        QVERIFY(selected >= 0);

        QMetaObject::invokeMethod(f.cells().at(2), "activated", Q_ARG(bool, true)); // will not take it
        QCOMPARE(f.controller.selectedTile(), selected);
        QCOMPARE(f.controller.focusArea(), BoardController::FocusArea::Board);
    }

    // The views only forward keys; the controller test runs the whole table.
    void theViewsForwardKeysToTheController_data()
    {
        QTest::addColumn<KeyRow>("row");
        const QList<KeyRow> rows = keyRows();
        for (const KeyRow &row : rows) {
            // Accepted, not accepted, modifiers passed on, and the view focus following Tab.
            if (QByteArrayList{"board 3", "board a", "board ctrl+3", "board tab", "pool ctrl+4"}.contains(row.name)) {
                QTest::newRow(row.name) << row;
            }
        }
    }
    void theViewsForwardKeysToTheController()
    {
        QFETCH(KeyRow, row);

        Fixture f(puzzleFor(row.start));
        VERIFY_LOADED(f.component);
        QVERIFY(f.boardView());
        QVERIFY(f.tilePool());
        enterStart(f.controller, row.start, row.area);
        QObject *target = row.area == BoardController::FocusArea::Pool ? f.tilePool() : f.boardView();

        QKeyEvent press(QEvent::KeyPress, row.key, Qt::KeyboardModifiers(row.modifiers));
        QCoreApplication::sendEvent(target, &press);
        QCOMPARE(press.isAccepted(), row.consumed);
        QCOMPARE(f.controller.currentCell(), row.currentCell);
        QCOMPARE(f.controller.selectedTile(), row.selectedTile);
        QCOMPARE(f.controller.focusArea(), row.areaAfter);
        QCOMPARE(f.controller.digitBuffer(), row.digitBuffer);
        QCOMPARE(f.cells().at(2)->property("text").toString(), row.cell2Text);
        QCOMPARE(f.cells().at(10)->property("text").toString(), row.cell10Text);
        QCOMPARE(f.controller.keyboardEngaged(), row.consumed);
        // The views follow the controller.
        QCOMPARE(f.boardView()->property("focus").toBool(), row.areaAfter == BoardController::FocusArea::Board);
        QCOMPARE(f.tilePool()->property("focus").toBool(), row.areaAfter == BoardController::FocusArea::Pool);
        QCOMPARE(f.cells().at(row.currentCell)->property("current").toBool(), true);
        const QList<QQuickItem *> tiles = f.tiles();
        for (int i = 0; i < tiles.size(); ++i) {
            QCOMPARE(tiles[i]->property("selected").toBool(), i == row.selectedTile);
            QCOMPARE(tiles[i]->property("used").toBool(), f.session.position().isUsed(i));
        }
    }

    void theScreenHostsAnOverlayAndTheProxiesLiveInIt()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        auto *screen = qobject_cast<QQuickItem *>(f.screen.get());
        QVERIFY(screen);
        QQuickItem *overlay = dragOverlayIn(screen);
        QVERIFY(overlay);
        QCOMPARE(overlay->parentItem(), screen);
        QCOMPARE(overlay->width(), screen->width());
        QCOMPARE(overlay->height(), screen->height());

        // Above the board, below the pause cover; only declaration order decides it.
        const QList<QQuickItem *> layers = screen->childItems();
        QCOMPARE(layers.size(), 3);
        QVERIFY2(layers.at(0)->property("spacing").isValid(), "the layout column comes first");
        QCOMPARE(layers.at(1), overlay);
        QVERIFY2(layers.at(2) == coverOf(screen), "the pause cover stays on top of the overlay");

        QVERIFY(!overlay->childItems().isEmpty()); // every tile put one here
        const QList<QQuickItem *> tiles = f.tiles();
        QCOMPARE(overlay->childItems().size(), tiles.size());
        const QList<QQuickItem *> proxies = overlay->childItems();
        for (QQuickItem *proxy : proxies) {
            QCOMPARE(proxy->isVisible(), false); // and none of them is drawn yet
        }
        // Each tile's own proxy lives in the overlay.
        for (int i = 0; i < tiles.size(); ++i) {
            QVERIFY2(proxyOf(overlay, tiles[i]), qPrintable(QStringLiteral("tile %1 has no proxy").arg(i)));
        }

        // Only the declaration: at these sizes a drag cannot tell the difference.
        QObject *proxy = proxyOf(overlay, tiles[0]);
        QVERIFY(proxy);
        const auto *item = qobject_cast<QQuickItem *>(proxy);
        QVERIFY(item);
        QVERIFY(item->width() > 0);
        QCOMPARE(attachedOf(proxy, QStringLiteral("Drag.hotSpot")).toPointF(), QPointF(item->width() / 2, item->height() / 2));
    }
    void onlyAnEmptyBlankOfTheRightKindAcceptsADrag()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QCOMPARE(cells[2]->property("cellKey").toString(), QStringLiteral("number"));
        QCOMPARE(cells[10]->property("cellKey").toString(), QStringLiteral("number"));
        QVERIFY(cells[0]->property("cellKey").toString().isEmpty()); // a given
        QVERIFY(cells[1]->property("cellKey").toString().isEmpty()); // an operator
        QVERIFY(cells[3]->property("cellKey").toString().isEmpty()); // an equals sign
        QVERIFY(cells[6]->property("cellKey").toString().isEmpty()); // a spacer

        QObject *area = dropAreaOf(cells[2]);
        QVERIFY(area);
        QCOMPARE(area->property("enabled").toBool(), true);
        QCOMPARE(area->property("keys").toStringList(), QStringList{QStringLiteral("number")});
        // A DropArea with no keys accepts unkeyed drags, so these are switched off too.
        for (const int cellIndex : {0, 1, 3, 6}) {
            QObject *closed = dropAreaOf(cells[cellIndex]);
            QVERIFY2(closed, qPrintable(QStringLiteral("cell %1 has no drop area").arg(cellIndex)));
            QVERIFY2(!closed->property("enabled").toBool(), qPrintable(QStringLiteral("cell %1 still takes drops").arg(cellIndex)));
        }

        // An answered blank takes no drop.
        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(area->property("enabled").toBool(), false);
        // The other blank is still open.
        QCOMPARE(dropAreaOf(cells[10])->property("enabled").toBool(), true);
    }
    void theDropAreaFollowsTheFilledRole()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        const QList<QQuickItem *> cells = f.cells();
        QObject *area = dropAreaOf(cells[2]);
        QVERIFY(area);
        QCOMPARE(cells[2]->property("filled").toBool(), false);
        QCOMPARE(cells[2]->property("text").toString(), QString());
        QCOMPARE(area->property("enabled").toBool(), true);

        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("filled").toBool(), true);
        QCOMPARE(cells[2]->property("text").toString(), QStringLiteral("3"));
        QCOMPARE(area->property("enabled").toBool(), false);

        // Clearing the cell accepts drops again.
        QVERIFY(f.controller.activateCell(2));
        QCOMPARE(cells[2]->property("filled").toBool(), false);
        QCOMPARE(cells[2]->property("text").toString(), QString());
        QCOMPARE(area->property("enabled").toBool(), true);
    }
    void aUsedTileCanNoLongerBeDragged()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QVERIFY(f.tiles().at(0)->isEnabled());

        f.controller.selectTile(0);
        QVERIFY(f.controller.activateCell(2));
        QVERIFY(f.tiles().at(0)->property("used").toBool());
        // Disabled, so it takes no pointer events and screen readers say so.
        QVERIFY(!f.tiles().at(0)->isEnabled());
        QVERIFY(QAccessible::queryAccessibleInterface(f.tiles().at(0))->state().disabled);
        // A tile still in the pool is untouched.
        QVERIFY(f.tiles().at(1)->isEnabled());
    }
    void eachTileCarriesTheKeyOfItsOwnKind()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QCOMPARE(f.tiles().at(0)->property("tileKey").toString(), QStringLiteral("number"));
        QCOMPARE(f.tiles().at(0)->property("index").toInt(), 0);
        QCOMPARE(f.tiles().at(3)->property("index").toInt(), 3);

        // A DropArea filters on Drag.keys and hands the cell Drag.source.
        QQuickItem *overlay = dragOverlayIn(f.screen.get());
        QVERIFY(overlay);
        QObject *proxy = proxyOf(overlay, f.tiles().at(0));
        QVERIFY(proxy);
        QCOMPARE(attachedOf(proxy, QStringLiteral("Drag.keys")).toStringList(), QStringList{QStringLiteral("number")});
        QCOMPARE(attachedOf(proxy, QStringLiteral("Drag.source")).value<QObject *>(), f.tiles().at(0));

        // The same board with an operator blank and an operator tile.
        Puzzle withOperator = grid();
        withOperator.grid[1] = OperatorCell{.op = Op::Add, .given = false};
        withOperator.pool.append(Tile::fromOp(Op::Add));
        Fixture g(withOperator);
        VERIFY_LOADED(g.component);
        QCOMPARE(g.cells().at(1)->property("cellKey").toString(), QStringLiteral("operator"));
        QCOMPARE(g.tiles().at(4)->property("tileKey").toString(), QStringLiteral("operator"));
        QCOMPARE(g.cells().at(1)->property("dropTarget").toBool(), false); // nothing is over it yet

        QQuickItem *operatorOverlay = dragOverlayIn(g.screen.get());
        QVERIFY(operatorOverlay);
        QObject *operatorProxy = proxyOf(operatorOverlay, g.tiles().at(4));
        QVERIFY(operatorProxy);
        QCOMPARE(attachedOf(operatorProxy, QStringLiteral("Drag.keys")).toStringList(), QStringList{QStringLiteral("operator")});
    }
    // Only the declaration; the behaviour is tested in mainwindowtest.
    void theReturnAnimationIsA150msOutCubic()
    {
        Fixture f;
        VERIFY_LOADED(f.component);
        QQuickItem *overlay = dragOverlayIn(f.screen.get());
        QVERIFY(overlay);
        QObject *proxy = proxyOf(overlay, f.tiles().at(0));
        QVERIFY(proxy);
        const QList<QObject *> steps = {f.tiles().at(0)->findChild<QObject *>(QStringLiteral("returnX")),
                                        f.tiles().at(0)->findChild<QObject *>(QStringLiteral("returnY"))};
        for (QObject *step : steps) {
            QVERIFY(step);
            QCOMPARE(step->property("duration").toInt(), 150);
            QCOMPARE(step->property("easing").value<QEasingCurve>().type(), QEasingCurve::OutCubic);
            QCOMPARE(step->property("target").value<QObject *>(), proxy);
        }
        QCOMPARE(steps[0]->property("property").toString(), QStringLiteral("x"));
        QCOMPARE(steps[1]->property("property").toString(), QStringLiteral("y"));

        // Animations off: the tile comes back at once.
        f.theme.setAnimationFactor(0.0);
        for (QObject *step : steps) {
            QCOMPARE(step->property("duration").toInt(), 0);
        }
    }
};

QTEST_MAIN(QmlLoadTest)
#include "qmlloadtest.moc"
