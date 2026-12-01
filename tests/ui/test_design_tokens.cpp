#include "design_tokens.h"
#include "theme_manager.h"

#include <QApplication>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <QtTest>

class DesignTokenTests final : public QObject
{
    Q_OBJECT

private slots:
    void stylesheetLoadsAndResolvesTokens()
    {
        const QString style = DesignTokens::styleSheet();
        QVERIFY(!style.isEmpty());
        QVERIFY(style.contains(QStringLiteral("#100E0C")));
        QVERIFY(style.contains(QStringLiteral("#D4AF37")));
        QVERIFY(!style.contains(QLatin1Char('@')));
        QVERIFY(style.contains(QStringLiteral("QWidget#Sidebar")));
        QVERIFY(style.contains(QStringLiteral("QListWidget#Navigation")));
        QVERIFY(style.contains(QStringLiteral("QPushButton#Primary:disabled")));
        QVERIFY(style.contains(QStringLiteral("QTableView::item:selected")));
        QVERIFY(!QPixmap(QStringLiteral(":/styles/icons/chevron-down.xpm")).isNull());
        QVERIFY(!QPixmap(QStringLiteral(":/styles/icons/chevron-up.xpm")).isNull());
    }

    void themeManagerAppliesAndPersistsDarkGold()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QSettings settings;
        QCOMPARE(ThemeManager::savedTheme(), ThemeId::DarkGold);

        auto *application = qobject_cast<QApplication *>(QCoreApplication::instance());
        QVERIFY(application);
        QVERIFY(ThemeManager::apply(*application, ThemeId::DarkGold));
        QCOMPARE(application->styleSheet(), DesignTokens::styleSheet());
        QCOMPARE(ThemeManager::savedTheme(), ThemeId::DarkGold);
        QCOMPARE(settings.value(QStringLiteral("appearance/theme")).toString(),
                 QStringLiteral("dark-gold"));
        QCOMPARE(ThemeManager::themeName(ThemeId::DarkGold), QStringLiteral("Dark Gold"));

        QPushButton primary(QStringLiteral("Primary"));
        primary.setObjectName(QStringLiteral("Primary"));
        primary.resize(140, 38);
        const auto fill = [&primary] {
            return primary.grab().toImage().pixelColor(18, primary.height() / 2);
        };
        QCOMPARE(fill(), QColor("#D4AF37"));
        primary.setEnabled(false);
        QCOMPARE(fill(), QColor("#191612"));

        settings.setValue(QStringLiteral("appearance/theme"), QStringLiteral("removed-theme"));
        QCOMPARE(ThemeManager::savedTheme(), ThemeId::DarkGold);
        QVERIFY(ThemeManager::apply(*application, ThemeManager::savedTheme()));
        QCOMPARE(application->styleSheet(), DesignTokens::styleSheet());
        QCOMPARE(settings.value(QStringLiteral("appearance/theme")).toString(),
                 QStringLiteral("dark-gold"));
        settings.remove(QStringLiteral("appearance/theme"));
    }
};

QTEST_MAIN(DesignTokenTests)
#include "test_design_tokens.moc"
