#include "mainwindow.h"
#include "theme_manager.h"
#include "language_manager.h"
#include <QLocale>

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("LeoRadar");
    QCoreApplication::setApplicationVersion("0.1.0");
    QCoreApplication::setOrganizationName("YoungLionOrganization");

    LanguageManager translator;
    const auto language = LanguageManager::resolveLanguage(
        LanguageManager::savedLanguage(), QLocale::system().name());
    if (translator.loadLanguage(language)) {
        if (!translator.isEmpty())
            app.installTranslator(&translator);
    } else {
        qWarning() << "LeoRadar: language catalog could not be loaded:" << language;
    }

    if (!ThemeManager::apply(app, ThemeManager::savedTheme()))
        qWarning() << "LeoRadar: theme resources could not be loaded; using the native Qt style.";
    ThemeManager::followSystemChanges(app);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    MainWindow window;
    window.show();
    return app.exec();
}
