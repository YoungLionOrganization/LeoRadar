#include "live_topology_view.h"

#include <QNetworkInterface>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <algorithm>
#include <QSignalSpy>
#include <QtTest>

class LiveTopologyViewTests final : public QObject
{
    Q_OBJECT

private slots:
    void presentsUnknownGatewayWithoutInventingRouter()
    {
        LiveTopologyView view;
        Device online;
        online.address = QHostAddress(QStringLiteral("192.168.10.20"));
        online.reachability = DeviceReachability::Reachable;
        Device unverified;
        unverified.address = QHostAddress(QStringLiteral("192.168.10.21"));
        unverified.reachability = DeviceReachability::Unknown;

        view.setSnapshot({online, unverified}, QHostAddress(QStringLiteral("192.168.10.0")),
                         24, 0, {}, true);
        QVERIFY(view.summary().contains(QStringLiteral("2 devices")));
        QVERIFY(view.summary().contains(QStringLiteral("1 reachable")));
        QVERIFY(view.summary().contains(QStringLiteral("1 unverified")));
        QCOMPARE(view.selectedDevice(), QString());
    }

    void doesNotShowInventoryWithoutAValidScope()
    {
        LiveTopologyView view;
        Device device;
        device.address = QHostAddress(QStringLiteral("192.168.40.10"));
        device.reachability = DeviceReachability::Reachable;
        view.setSnapshot({device}, QHostAddress(), -1, 0, {}, false);
        QVERIFY(view.summary().contains(QStringLiteral("No devices detected")));
    }

    void preservesSelectionAcrossIncrementalUpdates()
    {
        LiveTopologyView view;
        Device first;
        first.address = QHostAddress(QStringLiteral("192.168.20.10"));
        first.reachability = DeviceReachability::Reachable;
        view.setSnapshot({first}, QHostAddress(QStringLiteral("192.168.20.0")), 24, 0, {}, true);

        QSignalSpy selected(&view, &LiveTopologyView::deviceSelected);
        QVERIFY(selected.isValid());
        view.selectDevice(first.address.toString());
        QCOMPARE(view.selectedDevice(), first.address.toString());
        QCOMPARE(selected.count(), 1);

        Device second;
        second.address = QHostAddress(QStringLiteral("192.168.20.11"));
        second.reachability = DeviceReachability::Unknown;
        view.setSnapshot({first, second}, QHostAddress(QStringLiteral("192.168.20.0")),
                         24, 0, {}, true);
        QCOMPARE(view.selectedDevice(), first.address.toString());
        QCOMPARE(selected.count(), 1);
    }

    void identifiesOneGatewayOnlyFromSelectedInterfaceRoute()
    {
        const auto interfaces = QNetworkInterface::allInterfaces();
        auto it = std::find_if(interfaces.cbegin(), interfaces.cend(),
            [](const QNetworkInterface &iface) { return iface.isValid() && iface.index() > 0; });
        if (it == interfaces.cend())
            QSKIP("No network interface is available in this test environment.");

        LiveTopologyView view;
        const TopologyRoute route{QHostAddress(QStringLiteral("192.168.30.1")),
                                  it->name(), 10};
        view.setSnapshot({}, QHostAddress(QStringLiteral("192.168.30.0")), 24,
                         it->index(), {route}, false);
        const auto items = view.scene()->items();
        QVERIFY(items.size() >= 2);
        const bool gatewayEvidence = std::any_of(items.cbegin(), items.cend(),
            [](QGraphicsItem *item) {
                return item->toolTip().contains(QStringLiteral("selected interface"));
            });
        QVERIFY(gatewayEvidence);
    }
};

QTEST_MAIN(LiveTopologyViewTests)
#include "test_live_topology_view.moc"
