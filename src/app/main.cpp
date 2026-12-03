#include "mainwindow.h"
#include "theme_manager.h"
#include "language_manager.h"
#include <QLocale>

#include <QApplication>
#include <QIcon>
#include <QCommandLineParser>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("LeoRadar");
    QCoreApplication::setApplicationVersion(QStringLiteral(LEORADAR_VERSION));
    QCoreApplication::setOrganizationName("YoungLionOrganization");
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/leoradar.xpm")));

    LanguageManager translator;

    if (!ThemeManager::apply(app, ThemeManager::savedTheme()))
        qWarning() << "LeoRadar: theme resources could not be loaded; using the native Qt style.";
    ThemeManager::followSystemChanges(app);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    MainWindow window(nullptr, &translator);
    translator.captureUi(&window);
    if (!translator.applyPreference(LanguageManager::savedLanguage()))
        qWarning() << "LeoRadar: saved language catalog could not be loaded.";
    window.refreshLanguage();
    window.show();
    return app.exec();
}
