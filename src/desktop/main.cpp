/*
    SPDX-FileCopyrightText: 2026 Nemanja Hiršl <nemhirsl@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "generatorprovider.h"
#include "krossmath_version.h"
#include "mainwindow.h"
#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KIconTheme>
#include <KLocalizedString>
#include <KStyleManager>
#include <KWindowSystem>
#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <memory>

int main(int argc, char *argv[])
{
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    KStyleManager::initStyle();
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("krossmath"));

    KAboutData aboutData(QStringLiteral("krossmath"),
                         i18nc("@title", "KrossMath"),
                         QStringLiteral(KROSSMATH_VERSION_STRING),
                         i18nc("@info:credit", "Fill a crossword of arithmetic equations"),
                         KAboutLicense::GPL_V2,
                         i18nc("@info:credit", "(c) 2026 Nemanja Hiršl"),
                         QString(),
                         QStringLiteral("https://apps.kde.org/krossmath"));
    // GPL-2.0-or-later, as in the file headers.
    aboutData.setLicense(KAboutLicense::GPL_V2, KAboutLicense::OrLaterVersions);
    aboutData.addAuthor(i18nc("@info:credit", "Nemanja Hiršl"), i18nc("@info:credit", "Author"), QStringLiteral("nemhirsl@gmail.com"));
    KAboutData::setApplicationData(aboutData);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("krossmath")));
    KCrash::initialize();

    QCommandLineParser parser;
    aboutData.setupCommandLine(&parser);
    parser.process(app);
    aboutData.processCommandLine(&parser);

    // A second launch raises this window instead of opening the same save again.
    KDBusService service(KDBusService::Unique);

    auto *window = new KrossMath::MainWindow(std::make_unique<KrossMath::GeneratorProvider>());
    QObject::connect(&service, &KDBusService::activateRequested, window, [window] {
        window->show();
        KWindowSystem::updateStartupId(window->windowHandle());
        window->raise();
        KWindowSystem::activateWindow(window->windowHandle());
    });
    window->show();
    return app.exec();
}
