#include "device_details_widget.h"

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QtTest>

class DeviceDetailsWidgetTest final : public QObject
{
    Q_OBJECT

private slots:
    void startsWithNoSelectedDevice()
    {
        DeviceDetailsWidget widget;
        QVERIFY(!widget.copyIpButton()->isEnabled());
        QVERIFY(widget.ipAddress().isEmpty());
        QCOMPARE(widget.findChild<QTabWidget *>("device-details-tabs")->count(), 3);
        QVERIFY(!widget.findChild<QLabel *>("ports-empty-state"));
    }

    void missedObservationDoesNotDisplayOnline()
    {
        Device device;device.address=QHostAddress("192.168.1.20");
        device.notObservedInLatestScan=true;device.lastObservedUtc=QDateTime::currentDateTimeUtc();
        DeviceDetailsWidget widget;
        widget.setDevice(&device);
        const auto status=widget.findChild<QLabel *>("detail-status")->text();
        QVERIFY(status.contains(QStringLiteral("Son turda görülmedi")));
        QVERIFY(status.contains(QStringLiteral("Son gözlem:")));
        QVERIFY(!status.contains(QStringLiteral("Çevrimiçi")));
    }

    void historyMatchesMacAcrossDhcpChanges()
    {
        Device device; device.address=QHostAddress("192.168.1.20"); device.macAddress="aa:bb:cc:11:22:33";
        Device old=device; old.address=QHostAddress("192.168.1.2");
        Device other=device; other.macAddress="aa:bb:cc:11:22:44";
        HistoryEntry first; first.startedUtc=QDateTime::currentDateTimeUtc();first.devices={old};
        HistoryEntry second;second.startedUtc=first.startedUtc;second.devices={other};
        DeviceDetailsWidget widget;
        widget.setHistory({first,second});
        widget.setDevice(&device);
        auto *list=widget.findChild<QListWidget *>("device-history-list");
        QCOMPARE(list->count(),1);
        QVERIFY(list->item(0)->text().endsWith("192.168.1.2"));
    }

    void displaysOnlyObservedDeviceInformation()
    {
        Device device;
        device.address = QHostAddress("192.168.1.50");
        device.hostname = "workstation.local";
        device.macAddress = "aa:bb:cc:dd:ee:ff";
        device.vendor = "Example Vendor";
        device.latencyMs = 1.25;
        device.discoveryMethods = {
            DiscoveryMethod::Icmp, DiscoveryMethod::Arp, DiscoveryMethod::ReverseDns
        };
        device.reachability = DeviceReachability::Reachable;

        DeviceDetailsWidget widget;
        widget.setDevice(&device);

        QCOMPARE(widget.ipAddress(), "192.168.1.50");
        QCOMPARE(widget.findChild<QLabel *>("detail-hostname")->text(), "workstation.local");
        QCOMPARE(widget.findChild<QLabel *>("detail-status")->text(), "Çevrimiçi");
        QCOMPARE(widget.findChild<QLabel *>("detail-mac")->text(), "aa:bb:cc:dd:ee:ff");
        QCOMPARE(widget.findChild<QLabel *>("detail-vendor")->text(), "Example Vendor");
        QCOMPARE(widget.findChild<QLabel *>("detail-methods")->text(),
                 "ICMP · ARP · Reverse DNS");
        QCOMPARE(widget.findChild<QLabel *>("detail-latency")->text(), "1.25 ms");
        QVERIFY(widget.copyIpButton()->isEnabled());
    }

    void unknownDeviceIsNotReportedAsOffline()
    {
        Device device;
        device.address = QHostAddress("192.168.1.51");
        device.macAddress = "aa:bb:cc:dd:ee:01";
        device.discoveryMethods = {DiscoveryMethod::Arp};
        device.reachability = DeviceReachability::Unknown;

        DeviceDetailsWidget widget;
        widget.setDevice(&device);

        QCOMPARE(widget.findChild<QLabel *>("detail-status")->text(),
                 "Bilinmiyor · erişilebilirlik doğrulanmadı");
        QCOMPARE(widget.findChild<QLabel *>("detail-latency")->text(), "Ölçülmedi");
        QCOMPARE(widget.findChild<QLabel *>("detail-hostname")->text(), "Çözülmedi");

        widget.clear();
        QVERIFY(widget.ipAddress().isEmpty());
        QVERIFY(!widget.copyIpButton()->isEnabled());
        QCOMPARE(widget.findChild<QLabel *>("detail-status")->text(), "—");
    }
};

QTEST_MAIN(DeviceDetailsWidgetTest)
#include "test_device_details_widget.moc"
