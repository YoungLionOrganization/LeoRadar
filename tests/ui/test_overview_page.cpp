#include "overview_page.h"

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

class OverviewPageTests final : public QObject
{
    Q_OBJECT

private slots:
    void exposesMetricsAndUpdatesTargetContext()
    {
        OverviewPage page;
        auto values = page.findChildren<QLabel *>(QStringLiteral("MetricValue"));
        QCOMPARE(values.size(), 4);
        QCOMPARE(values.at(0)->text(), QStringLiteral("—"));
        QCOMPARE(values.at(3)->text(), QStringLiteral("—"));

        const auto *target = page.findChild<QLabel *>(QStringLiteral("ContextValue"));
        QVERIFY(target);
        QCOMPARE(target->text(), QStringLiteral("Etkin IPv4 adaptörü bekleniyor"));

        page.setDeviceMetrics(12, 9, 3);
        page.setTargetSummary(QStringLiteral("192.168.1.0/24"));
        QCOMPARE(values.at(0)->text(), QStringLiteral("12"));
        QCOMPARE(values.at(1)->text(), QStringLiteral("9"));
        QCOMPARE(values.at(2)->text(), QStringLiteral("3"));
        QCOMPARE(target->text(), QStringLiteral("192.168.1.0/24"));

        page.resetOpenPorts();
        QCOMPARE(values.at(3)->text(), QStringLiteral("—"));
    }

    void emitsQuickScanRequest()
    {
        OverviewPage page;
        QSignalSpy scanRequested(&page, &OverviewPage::scanRequested);
        QVERIFY(scanRequested.isValid());

        auto *button = page.findChild<QPushButton *>(QStringLiteral("Primary"));
        QVERIFY(button);
        button->click();
        QCOMPARE(scanRequested.count(), 1);
    }
};

QTEST_MAIN(OverviewPageTests)
#include "test_overview_page.moc"
