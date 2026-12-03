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
