#include "mainwindow.h"
#include "theme_manager.h"
#include "language_manager.h"
#include <QLocale>

#include <QApplication>
#include <QIcon>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QDebug>
#include <QTimer>
#include <QTemporaryDir>
#include <QSettings>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("LeoRadar");
    QCoreApplication::setApplicationVersion(QStringLiteral(LEORADAR_VERSION));
    QCoreApplication::setOrganizationName("YoungLionOrganization");
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/leoradar.xpm")));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption smoke(QStringLiteral("smoke-test"),QStringLiteral("Initialize the UI and exit without scanning."));
    parser.addOption(smoke);
    parser.process(app);
    QTemporaryDir smokeDirectory;
    if (parser.isSet(smoke)) {
        if (!smokeDirectory.isValid()) return 1;
        // Isolate settings and application data from the user's normal profile.
        QCoreApplication::setApplicationName(QStringLiteral("LeoRadarSmokeTest"));
        QCoreApplication::setOrganizationName(QStringLiteral("YoungLionSmokeTest"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,smokeDirectory.path());
        QStandardPaths::setTestModeEnabled(true);
    }

    LanguageManager translator;

    if (!ThemeManager::apply(app, ThemeManager::savedTheme()))
        qWarning() << "LeoRadar: theme resources could not be loaded; using the native Qt style.";
    ThemeManager::followSystemChanges(app);

    MainWindow window(nullptr, &translator);
    translator.captureUi(&window);
    if (!translator.applyPreference(LanguageManager::savedLanguage()))
        qWarning() << "LeoRadar: saved language catalog could not be loaded.";
    window.refreshLanguage();
    window.show();
    if (parser.isSet(smoke)) QTimer::singleShot(200,&app,&QCoreApplication::quit);
    return app.exec();
}
