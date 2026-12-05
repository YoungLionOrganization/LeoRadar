#include "workspace_page.h"
#include "live_topology_view.h"

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

class WorkspacePageTests final : public QObject
{
    Q_OBJECT

private slots:
    void exposesSessionConfiguration()
    {
        WorkspacePage page;
        auto *interval = page.findChild<QSpinBox *>(QStringLiteral("WorkspaceInterval"));
        auto *history = page.findChild<QCheckBox *>(QStringLiteral("WorkspaceRecordHistory"));
        QVERIFY(interval);
        QVERIFY(history);
        QCOMPARE(interval->minimum(), 1);
        QCOMPARE(interval->maximum(), 300);
        QCOMPARE(page.intervalSeconds(), 5);
        QVERIFY(page.recordHistory());

        interval->setValue(12);
        history->setChecked(false);
        QCOMPARE(page.intervalSeconds(), 12);
        QVERIFY(!page.recordHistory());
    }

    void emitsStartAndStopRequests()
    {
        WorkspacePage page;
        QSignalSpy startRequested(&page, &WorkspacePage::startRequested);
        QSignalSpy stopRequested(&page, &WorkspacePage::stopRequested);
        QVERIFY(startRequested.isValid());
        QVERIFY(stopRequested.isValid());

        auto *toggle = page.findChild<QPushButton *>(QStringLiteral("Primary"));
        QVERIFY(toggle);
        QVERIFY(!toggle->isEnabled());
        page.setStartEnabled(true);
        QVERIFY(toggle->isEnabled());
        toggle->click();
        QCOMPARE(startRequested.count(), 1);

        page.setSessionActive(true);
        toggle->click();
        QCOMPARE(stopRequested.count(), 1);
        QVERIFY(!page.findChild<QSpinBox *>(QStringLiteral("WorkspaceInterval"))->isEnabled());
    }

    void displaysSelectedDeviceInspector()
    {
        WorkspacePage page;
        Device device;
        device.address = QHostAddress(QStringLiteral("192.168.1.42"));
        device.hostname = QStringLiteral("workstation");
        device.vendor = QStringLiteral("Example Vendor");
        device.macAddress = QStringLiteral("AA:BB:CC:DD:EE:FF");
        device.reachability = DeviceReachability::Reachable;

        page.setSelectedDeviceDetails(&device);
        auto *details = page.findChild<QLabel *>(QStringLiteral("WorkspaceDeviceDetails"));
        QVERIFY(details);
        QVERIFY(details->text().contains(QStringLiteral("192.168.1.42")));
        QVERIFY(details->text().contains(QStringLiteral("workstation")));
        QVERIFY(details->text().contains(QStringLiteral("AA:BB:CC:DD:EE:FF")));

        page.setSelectedDeviceDetails(nullptr);
        QVERIFY(details->text().contains(QStringLiteral("topolojiden")));
    }

    void exposesLiveTopologyWidget()
    {
        WorkspacePage page;
        auto *topology = page.findChild<LiveTopologyView *>(QStringLiteral("LiveTopologyView"));
        QVERIFY(topology);
        QVERIFY(page.findChild<QCheckBox *>(QStringLiteral("WorkspaceShowUnverified")));
        QVERIFY(page.findChild<QCheckBox *>(QStringLiteral("WorkspaceAnimateConnections")));
    }

    void updatesSessionSummary()
    {
        WorkspacePage page;
        page.setSessionStatus(QStringLiteral("Canlı izleme · Sonraki tarama 4 s"));
        page.setScopeSummary(QStringLiteral("192.168.1.0/24"));
        page.setSessionMetrics(7, QStringLiteral("14:32"));

        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceStatus"))->text(),
                 QStringLiteral("Canlı izleme · Sonraki tarama 4 s"));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceScope"))->text(),
                 QStringLiteral("192.168.1.0/24"));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceCompletedCycles"))->text(),
                 QStringLiteral("7"));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceLastCompleted"))->text(),
                 QStringLiteral("14:32"));
    }
};

QTEST_MAIN(WorkspacePageTests)
#include "test_workspace_page.moc"
