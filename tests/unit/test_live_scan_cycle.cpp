#include "live_scan_cycle.h"
#include <QtTest>
class LiveScanTests final : public QObject {
    Q_OBJECT
private slots:
    void missingHostsLoseCurrentLatencyNotIdentity() {
        LiveScanCycle first;
        DeviceObservation obs;obs.address=QHostAddress("192.168.1.2");obs.reachable=true;
        obs.latencyMs=2.0;obs.macAddress="aa:bb:cc:11:22:33";
        const auto now=QDateTime::currentDateTimeUtc();
        QString error;
        QVERIFY(first.observe(obs,now,error));
        LiveScanCycle next;
        ScanReport report;report.totalTargets=254;report.completedTargets=254;
        const auto missed=next.missed(first.observations(),report);
        QCOMPARE(missed.size(),1);
        QVERIFY(missed.first().reachability==DeviceReachability::Unknown);
        QVERIFY(!missed.first().latencyMs);
        QVERIFY(missed.first().notObservedInLatestScan);
        QCOMPARE(missed.first().lastObservedUtc,now);
        QCOMPARE(missed.first().macAddress,obs.macAddress);
        QVERIFY(next.observations().isEmpty());
        report.cancelled=true;
        QVERIFY(next.missed(first.observations(),report).isEmpty());
        report.cancelled=false;report.completedTargets=1;
        QVERIFY(next.missed(first.observations(),report).isEmpty());
        report.completedTargets=254;report.error="failure";
        QVERIFY(next.missed(first.observations(),report).isEmpty());
    }
    void observedDevicesRetainIdentityButNotStaleLiveness()
    {
        const auto previousTime = QDateTime::currentDateTimeUtc().addSecs(-300);
        Device previous;
        previous.address = QHostAddress("192.168.1.22");
        previous.hostname = "workstation.local";
        previous.macAddress = "aa:bb:cc:11:22:22";
        previous.vendor = "Example Vendor";
        previous.latencyMs = 4.5;
        previous.discoveryMethods = {DiscoveryMethod::Icmp, DiscoveryMethod::Arp};
        previous.reachability = DeviceReachability::Reachable;
        previous.lastObservedUtc = previousTime;
        previous.notObservedInLatestScan = true;

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});

        DeviceObservation observation;
        observation.address = previous.address;
        observation.method = DiscoveryMethod::Arp;
        const auto now = QDateTime::currentDateTimeUtc();
        QString error;
        QVERIFY(cycle.observe(observation, now, error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->hostname, previous.hostname);
        QCOMPARE(current->macAddress, previous.macAddress);
        QCOMPARE(current->vendor, previous.vendor);
        QVERIFY(current->discoveryMethods.contains(DiscoveryMethod::Icmp));
        QVERIFY(current->discoveryMethods.contains(DiscoveryMethod::Arp));
        QCOMPARE(current->reachability, DeviceReachability::Unknown);
        QVERIFY(!current->latencyMs);
        QCOMPARE(current->lastObservedUtc, now);
        QVERIFY(!current->notObservedInLatestScan);

        ScanReport report;
        report.totalTargets = 254;
        report.completedTargets = 254;
        QVERIFY(cycle.missed({previous}, report).isEmpty());
    }

    void newCycleDoesNotInheritStaleReachability() {
        LiveScanCycle cycle;
        DeviceObservation obs;obs.address=QHostAddress("192.168.1.2");obs.method=DiscoveryMethod::ReverseDns;
        obs.hostname="example.local";
        QString error;const auto now=QDateTime::currentDateTimeUtc();
        QVERIFY(!cycle.observe(obs,now,error));
        obs.method=DiscoveryMethod::Arp;
        QVERIFY(cycle.observe(obs,now,error));
        QVERIFY(cycle.find(obs.address)->reachability==DeviceReachability::Unknown);
        QVERIFY(!cycle.find(obs.address)->latencyMs);
        obs.method=DiscoveryMethod::ReverseDns;
        QVERIFY(cycle.observe(obs,now.addSecs(1),error));
        QCOMPARE(cycle.find(obs.address)->lastObservedUtc,now);
    }
};
QTEST_APPLESS_MAIN(LiveScanTests)
#include "test_live_scan_cycle.moc"
