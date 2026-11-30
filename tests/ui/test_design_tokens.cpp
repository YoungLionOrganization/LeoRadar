#include "design_tokens.h"

#include <QtTest>

class DesignTokenTests final : public QObject
{
    Q_OBJECT

private slots:
    void stylesheetLoadsAndResolvesTokens()
    {
        const QString style = DesignTokens::styleSheet();
        QVERIFY(!style.isEmpty());
        QVERIFY(style.contains(QStringLiteral("#0D1520")));
        QVERIFY(style.contains(QStringLiteral("#E6EDF5")));
        QVERIFY(!style.contains(QStringLiteral("@COLOR_")));
        QVERIFY(!style.contains(QStringLiteral("@PX_")));
        QVERIFY(!style.contains(QStringLiteral("@FONT_")));
        QVERIFY(style.contains(QStringLiteral("Inter")));
    }
};

QTEST_MAIN(DesignTokenTests)
#include "test_design_tokens.moc"
