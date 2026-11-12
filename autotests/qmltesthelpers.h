/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QList>
#include <QObject>
#include <QQuickItem>
#include <QVariant>

namespace KrossMathTest
{

/// Repeater delegates have no QObject parent, so they are taken from the Repeater in model order.
inline QList<QQuickItem *> delegatesIn(QObject *root, const QString &repeaterName)
{
    QList<QQuickItem *> delegates;
    QObject *repeater = root ? root->findChild<QObject *>(repeaterName) : nullptr;
    for (int i = 0; repeater && i < repeater->property("count").toInt(); ++i) {
        QQuickItem *delegate = nullptr;
        QMetaObject::invokeMethod(repeater, "itemAt", Q_RETURN_ARG(QQuickItem *, delegate), Q_ARG(int, i));
        delegates.append(delegate);
    }
    return delegates;
}

inline QList<QQuickItem *> cellsIn(QObject *root)
{
    return delegatesIn(root, QStringLiteral("cells"));
}

inline QList<QQuickItem *> tilesIn(QObject *root)
{
    return delegatesIn(root, QStringLiteral("tiles"));
}

inline QQuickItem *dragOverlayIn(QObject *root)
{
    return root ? root->findChild<QQuickItem *>(QStringLiteral("dragOverlay")) : nullptr;
}

inline QQuickItem *faceOf(QObject *delegate)
{
    return delegate ? delegate->findChild<QQuickItem *>(QStringLiteral("face")) : nullptr;
}

inline QObject *borderOf(QObject *face)
{
    return face ? face->property("border").value<QObject *>() : nullptr;
}

/// The mouse area a cell takes its clicks through.
inline QQuickItem *mouseAreaOf(QObject *cell)
{
    return cell ? cell->findChild<QQuickItem *>(QStringLiteral("mouseArea")) : nullptr;
}

inline QQuickItem *coverOf(QObject *screen)
{
    return screen ? screen->findChild<QQuickItem *>(QStringLiteral("boardCover")) : nullptr;
}

/// Only a proxy shown in @p overlay counts.
inline QQuickItem *proxyOf(QQuickItem *overlay, QObject *tile)
{
    auto *proxy = tile ? tile->findChild<QQuickItem *>(QStringLiteral("proxy")) : nullptr;
    return proxy && proxy->parentItem() == overlay ? proxy : nullptr;
}

}
