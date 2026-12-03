#include "network_map.h"
#include <QtTest>

class NetworkMapTests final : public QObject
{
    Q_OBJECT
private slots:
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
