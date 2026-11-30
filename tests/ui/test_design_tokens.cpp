#include "design_tokens.h"
#include "theme_manager.h"

#include <QApplication>
#include <QSettings>

#include <QtTest>

class DesignTokenTests final : public QObject
{
    Q_OBJECT

private slots:
    void stylesheetLoadsAndResolvesTokens()
    {
        const QString style = DesignTokens::styleSheet();
        QVERIFY(!style.isEmpty());
        QVERIFY(style.contains(QStringLiteral("#0B0C0A")));
        QVERIFY(style.contains(QStringLiteral("#F4EAD2")));
        QVERIFY(!style.contains(QStringLiteral("@COLOR_")));
        QVERIFY(!style.contains(QStringLiteral("@PX_")));
        QVERIFY(!style.contains(QStringLiteral("@FONT_")));
        QVERIFY(style.contains(QStringLiteral("Inter")));
        QVERIFY(style.contains(QStringLiteral("#D6A84B")));
        QVERIFY(style.contains(QStringLiteral("#F0C96A")));
        QVERIFY(style.contains(QStringLiteral("QListWidget#Navigation")));
        QVERIFY(style.contains(QStringLiteral("QPushButton#Primary")));
        QVERIFY(style.contains(QStringLiteral("QTableView::item:selected")));
        QCOMPARE(DesignTokens::successColor(), QStringLiteral("#79B98B"));
        QCOMPARE(DesignTokens::secondaryTextColor(), QStringLiteral("#D0C4A6"));
        QVERIFY(!style.contains(QStringLiteral("#2796DC")));
    }

    void themeManagerAppliesAndPersistsDarkGold()
    {
        QSettings settings;
        settings.remove(QStringLiteral("appearance/theme"));

        auto *application = qobject_cast<QApplication *>(QCoreApplication::instance());
        QVERIFY(application);
        QVERIFY(ThemeManager::apply(*application, ThemeId::DarkGold));
        QCOMPARE(application->styleSheet(), DesignTokens::styleSheet());
        QCOMPARE(ThemeManager::savedTheme(), ThemeId::DarkGold);
        QCOMPARE(settings.value(QStringLiteral("appearance/theme")).toString(),
                 QStringLiteral("dark-gold"));
        QCOMPARE(ThemeManager::themeName(ThemeId::DarkGold), QStringLiteral("Dark Gold"));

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
