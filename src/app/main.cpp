#include "mainwindow.h"
#include "theme_manager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("LeoRadar");
    QCoreApplication::setApplicationVersion("0.1.0");
    QCoreApplication::setOrganizationName("YoungLionOrganization");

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
