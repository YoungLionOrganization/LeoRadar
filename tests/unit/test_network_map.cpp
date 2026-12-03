#include "network_map.h"
#include <QtTest>

class NetworkMapTests final : public QObject
{
    Q_OBJECT
private slots:

    void performanceReadingsDoNotInventMeasurements()
    {
        Device d; d.address = QHostAddress("192.168.1.2");
        using L = MapPerformanceLayer;
        using H = MapHeatLevel;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Latency).level == H::Unknown);
        d.latencyMs = 20;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Latency).level == H::Good);
        d.latencyMs = 100;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Latency).level == H::Fair);
        d.latencyMs = 101;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Latency).level == H::Poor);
        d.latencyMs = -1;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Latency).level == H::Unknown);
        QVERIFY(NetworkPerformanceModel::reading(d, L::Reachability).level == H::Unknown);
        d.reachability = DeviceReachability::Reachable;
        QVERIFY(NetworkPerformanceModel::reading(d, L::Reachability).level == H::Good);
        for (auto layer : {L::PacketLoss, L::Traffic, L::Bandwidth, L::WifiSignal, L::LinkQuality})
            QVERIFY(!NetworkPerformanceModel::reading(d, layer).value.has_value());
    }

    void historyUsesOnlyCompletedMatchingScans()
    {
        Device d; d.address = QHostAddress("192.168.1.2");
        d.reachability = DeviceReachability::Reachable;
        HistoryEntry a;
        a.request.network = QHostAddress("192.168.1.0");
        a.request.prefixLength = 24;
        a.request.interfaceIndex = 2;
        a.report.completedTargets = a.report.totalTargets = 254;
        a.devices = {d, d};
        HistoryEntry b = a; b.devices.clear();
        HistoryEntry cancelled = a; cancelled.report.cancelled = true;
        HistoryEntry partial = a; partial.report.completedTargets = 5;
        HistoryEntry other = a; other.request.interfaceIndex = 3;
        HistoryEntry failed = a; failed.report.error = "failed";
        const auto history = NetworkPerformanceModel::detectionHistory(
            {a,b,cancelled,partial,other,failed}, a.request.network, 24, 2);
        QCOMPARE(history.scans, 2);
        QCOMPARE(history.detections.value(d.address.toIPv4Address()), 1);
        const auto rate = NetworkPerformanceModel::reading(d, MapPerformanceLayer::DetectionRate, history);
        QVERIFY(rate.value.has_value());
        QCOMPARE(*rate.value, 50.0);
        QVERIFY(rate.level == MapHeatLevel::Poor);
        QVERIFY(!NetworkPerformanceModel::reading(d, MapPerformanceLayer::DetectionRate,
            MapDetectionHistory{1, {}}).value.has_value());
    }
    void partitionsAndSortsActualIpv4Observations()
    {
        Device a; a.address = QHostAddress("192.168.2.10");
        Device b; b.address = QHostAddress("192.168.1.100");
        Device c; c.address = QHostAddress("192.168.1.2");
        Device outside; outside.address = QHostAddress("192.168.16.1");
        Device ipv6; ipv6.address = QHostAddress("2001:db8::1");
        const auto groups = NetworkMapModel::groups({a,b,c,c,outside,ipv6}, QHostAddress("192.168.0.0"), 20);
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups[0].cidr(), QStringLiteral("192.168.1.0/24"));
        QCOMPARE(groups[0].devices.size(), 2);
        QCOMPARE(groups[0].devices[0].address, c.address);
        QCOMPARE(groups[0].devices[1].address, b.address);
        QCOMPARE(groups[1].devices[0].address, a.address);
    }

    void respectsSmallScopesAndTypedFilters()
    {
        Device a; a.address = QHostAddress("192.168.1.65"); a.hostname = "NAS";
        a.reachability = DeviceReachability::Reachable;
        Device b; b.address = QHostAddress("192.168.1.66"); b.macAddress = "AA:BB:CC:00:11:22";
        const QHostAddress scope("192.168.1.64");
        const auto reachable = NetworkMapModel::groups({a,b}, scope, 26, "nas", MapStatusFilter::Reachable);
        QCOMPARE(reachable.size(), 1);
        QCOMPARE(reachable[0].cidr(), QStringLiteral("192.168.1.64/26"));
        QCOMPARE(reachable[0].devices.size(), 1);
        QCOMPARE(reachable[0].devices[0].address, a.address);
        const auto unknown = NetworkMapModel::groups({a,b}, scope, 26, "aa:bb", MapStatusFilter::Unknown);
        QCOMPARE(unknown.size(), 1);
        QCOMPARE(unknown[0].devices[0].address, b.address);
        QVERIFY(NetworkMapModel::groups({a,b}, scope, 26, "nas", MapStatusFilter::Unknown).isEmpty());
        QVERIFY(NetworkMapModel::groups({a,b}, scope, 0).isEmpty());
        QVERIFY(NetworkMapModel::groups({}, scope, 26).isEmpty());
    }
};

QTEST_APPLESS_MAIN(NetworkMapTests)
#include "test_network_map.moc"
