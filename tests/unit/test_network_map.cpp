#include "network_map.h"
#include "network_topology.h"
#include "physical_map.h"
#include "physical_location.h"
#include <QJsonArray>
#include <QtTest>
#include <cmath>
#include <QTimeZone>

class NetworkMapTests final : public QObject
{
    Q_OBJECT
private slots:
    void localTopologyNeighborsRejectAmbiguousChassis()
    {
        const auto neighbors=NetworkTopology::localNeighbors("lldp.eth0.via=LLDP\nlldp.eth0.chassis.mac=aa:bb:cc:11:22:33\nlldp.eth0.port.ifname=swp1\n"
            "lldp.eth1.via=LLDP\nlldp.eth1.chassis.mac=aa:bb:cc:11:22:44\nlldp.eth1.chassis.mac=aa:bb:cc:11:22:55\n");
        QCOMPARE(neighbors.size(),1);
        QCOMPARE(neighbors.first().port,QStringLiteral("swp1"));
        QVERIFY(neighbors.first().evidence==TopologyEvidence::Lldp);
    }

    void topologyDistinguishesRoutesAssociationsAndLogicalMembership()
    {
        const auto routes=NetworkTopology::linuxDefaultRoutes(
            "Iface Destination Gateway Flags RefCnt Use Metric Mask MTU Window IRTT\n"
            "wlan0 00000000 FE01A8C0 0003 0 0 600 00000000 0 0 0\n"
            "eth0 00000000 0101A8C0 0003 0 0 100 00000000 0 0 0\n"
            "eth1 00000000 0101A8C0 0001 0 0 0 00000000 0 0 0\n");
        QCOMPARE(routes.size(),2);
        QCOMPARE(routes.first().interfaceName,QStringLiteral("eth0"));
        QCOMPARE(routes.last().gateway,QHostAddress("192.168.1.254"));
        Device local;local.address=QHostAddress("192.168.1.10");local.macAddress="aa:bb:cc:11:22:33";
        Device peer;peer.address=QHostAddress("192.168.1.11");peer.macAddress="aa:bb:cc:11:22:44";
        Device other;other.address=QHostAddress("192.168.1.12");other.macAddress="aa:bb:cc:11:22:55";
        const auto now=QDateTime::currentDateTimeUtc();
        QJsonObject feed{{"schema",1},{"scope","192.168.1.0/24"},{"measuredUtc",now.toString(Qt::ISODateWithMs)},
            {"links",QJsonArray{QJsonObject{{"fromMac",peer.macAddress},{"toMac",other.macAddress},{"type","lldp"},{"port","eth1"},{"vlan",10}}}}};
        const auto graph=NetworkTopology::build({local,peer,other},QHostAddress("192.168.1.0"),24,"wlan0",
            {local.address.toString()},routes,{},{{peer.macAddress,{"phy0-ap0",-55,2412}}},"router",feed,now);
        QCOMPARE(graph.links.size(),3);
        QVERIFY(graph.infrastructure.contains("gateway:192.168.1.254"));
        QVERIFY(!graph.infrastructure.contains("gateway:192.168.1.1"));
        QVERIFY(graph.links.first().evidence==TopologyEvidence::Route);
        QVERIFY(graph.links.last().evidence==TopologyEvidence::Lldp);
        const auto history=NetworkTopology::build({local,peer,other},QHostAddress("192.168.1.0"),24,"wlan0",
            {local.address.toString()},routes,{},{},"router",feed,now,true);
        QCOMPARE(history.links.size(),3);
        for (const auto &link:history.links) QVERIFY(link.evidence==TopologyEvidence::Logical);
        const auto stale=NetworkTopology::build({peer,other},QHostAddress("192.168.1.0"),24,"",{}, {},{},{},"",feed,now.addSecs(180));
        QVERIFY(stale.links.first().evidence==TopologyEvidence::Stale);
        QCOMPARE(stale.links.size(),3);
    }

    void wirelessAssociationsUseExplicitEvidence()
    {
        const auto link=PhysicalLocation::connectedLink("Connected to aa:bb:cc:11:22:33 (on wlan0)\n\tfreq: 2412\n\tsignal: -61 dBm\n");
        QVERIFY(link && link->dbm && *link->dbm==-61);
        QCOMPARE(link->accessPoint,QStringLiteral("aa:bb:cc:11:22:33"));
        QCOMPARE(link->frequencyMHz,2412);
        QVERIFY(!PhysicalLocation::connectedLink("Not connected.\n"));
        const auto clients=PhysicalLocation::routerAssociations(
            "LEORADAR_UBUS phy0-ap0\n{\"freq\":2412,\"clients\":{"
            "\"aa:bb:cc:11:22:33\":{\"assoc\":true,\"signal\":-55},"
            "\"aa:bb:cc:11:22:44\":{\"assoc\":false,\"signal\":-40},"
            "\"aa:bb:cc:11:22:55\":{\"assoc\":true}}}\n"
            "LEORADAR_IW phy1-ap0\nStation aa:bb:cc:11:22:33 (on phy1-ap0)\n\tsignal: -70 dBm\n");
        QCOMPARE(clients.size(),2);
        QCOMPARE(clients.value("aa:bb:cc:11:22:33").accessPoint,QStringLiteral("phy0-ap0"));
        QVERIFY(clients.value("aa:bb:cc:11:22:33").dbm==std::optional<int>(-55));
        QVERIFY(!clients.value("aa:bb:cc:11:22:55").dbm);
        const auto fallback=PhysicalLocation::routerAssociations(
            "LEORADAR_IWINFO wlan0\n{\"results\":[{\"mac\":\"AA:BB:CC:11:22:33\",\"signal\":-63}]}\n");
        QCOMPARE(fallback.size(),1);
        QVERIFY(fallback.value("aa:bb:cc:11:22:33").dbm==std::optional<int>(-63));
    }

    void signalEvidenceDoesNotInventCoordinates()
    {
        PhysicalMap map;
        const auto floor=map.addFloor("Home");
        const auto now=QDateTime::currentDateTimeUtc();
        const QString mac="aa:bb:cc:11:22:33";
        QJsonObject feed{{"schema",1},{"floor",floor},{"measuredUtc",now.toString(Qt::ISODateWithMs)},
            {"anchors",QJsonArray{QJsonObject{{"id","a"},{"name","Living room AP"}},
                QJsonObject{{"id","b"},{"name","Office AP"}}}},
            {"observations",QJsonArray{QJsonObject{{"mac",mac},{"anchor","a"},{"rssiDbm",-45}},
                QJsonObject{{"mac",mac},{"anchor","b"},{"rssiDbm",-72}}}}};
        const auto evidence=PhysicalLocation::signalEvidence(feed,map,now);
        QCOMPARE(evidence.value(mac).dbm,-45);
        QCOMPARE(evidence.value(mac).anchors,2);
        QCOMPARE(evidence.value(mac).anchor,QStringLiteral("Living room AP"));
        QVERIFY(PhysicalLocation::estimates(feed,map,now).isEmpty());
        QVERIFY(PhysicalLocation::signalEvidence(feed,map,now.addSecs(31)).isEmpty());
        QVERIFY(PhysicalLocation::rangeHints(feed,map,now).isEmpty());
        feed["widthMeters"]=10;feed["heightMeters"]=5;
        feed["anchors"]=QJsonArray{QJsonObject{{"id","a"},{"xMeters",2},{"yMeters",1}}};
        feed["observations"]=QJsonArray{QJsonObject{{"mac",mac},{"anchor","a"},{"distanceMeters",3}}};
        const auto hints=PhysicalLocation::rangeHints(feed,map,now);
        QCOMPARE(hints.value(mac).size(),1);
        QCOMPARE(hints.value(mac).first().anchor,QPointF(0.2,0.2));
        QCOMPARE(hints.value(mac).first().normalizedRadius,QPointF(0.3,0.6));
        QVERIFY(PhysicalLocation::estimates(feed,map,now).isEmpty());
    }
    void automaticLocationRequiresFreshNonCollinearRanges()
    {
        PhysicalMap layout;
        const auto floor=layout.addFloor("Office");
        const auto now=QDateTime::currentDateTimeUtc();
        const QString mac="aa:bb:cc:11:22:33";
        QJsonObject feed{{"schema",1},{"floor",floor},{"measuredUtc",now.toString(Qt::ISODateWithMs)},
            {"widthMeters",10},{"heightMeters",10},
            {"anchors",QJsonArray{QJsonObject{{"id","a"},{"xMeters",0},{"yMeters",0}},
                QJsonObject{{"id","b"},{"xMeters",10},{"yMeters",0}},
                QJsonObject{{"id","c"},{"xMeters",0},{"yMeters",10}}}},
            {"observations",QJsonArray{QJsonObject{{"mac",mac},{"anchor","a"},{"distanceMeters",5.0}},
                QJsonObject{{"mac",mac},{"anchor","b"},{"distanceMeters",std::sqrt(65.0)}},
                QJsonObject{{"mac",mac},{"anchor","c"},{"distanceMeters",std::sqrt(45.0)}}}}};
        const auto estimates=PhysicalLocation::estimates(feed,layout,now);
        QVERIFY(estimates.contains(mac));
        QVERIFY(qAbs(estimates.value(mac).position.x()-0.3)<0.001);
        QVERIFY(qAbs(estimates.value(mac).position.y()-0.4)<0.001);
        QVERIFY(PhysicalLocation::estimates(feed,layout,now.addSecs(60)).isEmpty());
        auto observations=feed.value("observations").toArray();
        auto rssi=observations[0].toObject();
        rssi.remove("distanceMeters");
        rssi["rssiDbm"]=-40.0-20.0*std::log10(5.0);
        rssi["referenceDbmAt1m"]=-40;
        rssi["pathLossExponent"]=2;
        observations[0]=rssi;
        feed["observations"]=observations;
        QVERIFY(PhysicalLocation::estimates(feed,layout,now).contains(mac));
        rssi.remove("referenceDbmAt1m");
        observations[0]=rssi;
        feed["observations"]=observations;
        QVERIFY(PhysicalLocation::estimates(feed,layout,now).isEmpty());
        rssi["referenceDbmAt1m"]=-40;
        observations[0]=rssi;
        feed["observations"]=observations;
        auto anchors=feed.value("anchors").toArray(); anchors[2]=QJsonObject{{"id","c"},{"xMeters",5},{"yMeters",0}};
        feed["anchors"]=anchors;
        QVERIFY(PhysicalLocation::estimates(feed,layout,now).isEmpty());
        const auto readings=PhysicalLocation::stationSignals("Station aa:bb:cc:11:22:33 (on wlan0)\n\tsignal: -54 [-54] dBm\n\tsignal avg: -60 dBm\n");
        QCOMPARE(readings.value(mac),-54);
    }

    void physicalMapPersistsOnlyExplicitMacPlacement()
    {
        PhysicalMap map;
        const auto ground = map.addFloor("Ground");
        const auto upper = map.addFloor("Upper");
        QVERIFY(!ground.isEmpty() && ground != upper);
        Device d; d.address = QHostAddress("192.168.1.2");
        QVERIFY(!map.place(d, ground, {0.2,0.5}));
        d.macAddress = "aa:bb:cc:11:22:33";
        QVERIFY(!map.place(d, "invalid", {0.2,0.5}));
        QVERIFY(!map.place(d, ground, {-0.1,0.5}));
        QVERIFY(map.place(d, ground, {0.2,0.5}, "Office"));
        auto moved = d; moved.address = QHostAddress("192.168.1.30");
        auto restored = PhysicalMap::fromJson(map.toJson());
        QVERIFY(restored.has_value());
        QVERIFY(restored->location(moved).has_value());
        QCOMPARE(restored->location(moved)->room, QStringLiteral("Office"));
        QCOMPARE(restored->location(moved)->position, QPointF(0.2,0.5));
        moved.macAddress = "aa:bb:cc:11:22:44";
        QVERIFY(!restored->location(moved).has_value());
        QVERIFY(restored->removeFloor(ground));
        QVERIFY(!restored->location(d).has_value());
        QVERIFY(restored->hasFloor(upper));
        QVERIFY(!PhysicalMap::fromJson(QJsonObject{{"schema",2}}).has_value());
    }

    void recognizesRealWorldHostnames()
    {
        using K = MapDeviceKind;
        const QVector<QPair<QString, K>> cases = {
            {"OPPO-A5i.netis.cc", K::Phone},
            {"TECNO-SPARK-40-Pro.netis.cc", K::Phone},
            {"Android_PQPSFQFD.local", K::Phone},
            {"Xiaomi-Pad-7.netis.cc", K::Tablet},
            {"redmi7.netis.cc", K::Phone},
            {"_gateway", K::Router},
            {"Galaxy-Tab-S9.local", K::Tablet},
            {"Android-TV.local", K::Television},
            {"ESP32S3.local", K::IoT},
            {"DESKTOP-ABC.local", K::Computer},
            {"random-host.router.example", K::Unknown},
            {"cavan.netis.cc", K::Unknown}
        };
        for (const auto &entry : cases) {
            Device d; d.hostname = entry.first;
            QCOMPARE(int(NetworkSecurityModel::classify(d).kind), int(entry.second));
        }
        Device local; local.hostname = "cavan"; local.address = QHostAddress("192.168.1.107");
        const auto a = NetworkSecurityModel::assess({local}, {}, false, {}, {local.address.toString()})
            .value(local.address.toIPv4Address());
        QVERIFY(a.kind == K::Computer && a.localAddressEvidence);
        QVERIFY(a.confidence == MapDeviceConfidence::Low);
        local.hostname = "OPPO-Pad-2";
        QVERIFY(NetworkSecurityModel::classify(local).kind == K::Tablet);
        local.hostname = "random"; local.vendor = "Xiaomi";
        QVERIFY(NetworkSecurityModel::classify(local).kind == K::Unknown);
    }
    void securityClassificationAndEvidence()
    {
        Device d; d.address = QHostAddress("192.168.1.2");
        d.hostname = "iphone-12"; d.macAddress = "aa:bb:cc:00:11:22";
        auto assessment = NetworkSecurityModel::classify(d);
        QVERIFY(assessment.kind == MapDeviceKind::Phone);
        QVERIFY(assessment.confidence == MapDeviceConfidence::Medium);
        d.hostname.clear(); d.vendor = "Apple";
        QVERIFY(NetworkSecurityModel::classify(d).kind == MapDeviceKind::Unknown);
        d.vendor = "Synology";
        QVERIFY(NetworkSecurityModel::classify(d).kind == MapDeviceKind::Nas);
        QVERIFY(NetworkSecurityModel::classify(d).confidence == MapDeviceConfidence::Low);
        Device previous = d; previous.macAddress = "aa:bb:cc:00:11:33";
        auto moved = d; moved.address = QHostAddress("192.168.1.3");
        auto results = NetworkSecurityModel::assess({d,moved}, {previous}, true,
            {NetworkSecurityModel::identity(d)});
        assessment = results.value(d.address.toIPv4Address());
        QVERIFY(assessment.trusted && assessment.newlyObserved && assessment.addressReassigned && assessment.multipleAddresses);
        QVERIFY(!NetworkSecurityModel::assess({d},{},false).value(d.address.toIPv4Address()).newlyObserved);
        d.macAddress.clear();
        QVERIFY(NetworkSecurityModel::identity(d).isEmpty());
        QVERIFY(!NetworkSecurityModel::assess({d},{},false,{QString()}).value(d.address.toIPv4Address()).trusted);
    }
    void timeMachineTracksDhcpAndAvoidsIncompleteComparisons()
    {
        HistoryEntry old;
        old.startedUtc = QDateTime::fromMSecsSinceEpoch(1000, QTimeZone::utc());
        old.request.network = QHostAddress("192.168.1.0");
        old.request.prefixLength = 24;
        old.report.completedTargets = old.report.totalTargets = 254;
        Device a; a.address = QHostAddress("192.168.1.2"); a.macAddress = "aa:bb:cc:00:11:22";
        a.hostname = "old"; a.latencyMs = 3;
        Device b; b.address = QHostAddress("192.168.1.3");
        old.devices = {a,b};
        auto newer = old;
        newer.startedUtc = old.startedUtc.addSecs(10);
        a.address = QHostAddress("192.168.1.4"); a.hostname = "new"; a.latencyMs = 25;
        Device c; c.address = QHostAddress("192.168.1.2"); c.macAddress = "aa:bb:cc:00:11:33";
        newer.devices = {a,c};
        auto partial = old; partial.startedUtc = old.startedUtc.addSecs(5); partial.report.cancelled = true;
        const auto timeline = NetworkTimeMachine::timeline({newer,partial,old});
        QVERIFY(!NetworkTimeMachine::frame(timeline,0).comparable);
        QVERIFY(!NetworkTimeMachine::frame(timeline,1).comparable);
        const auto frame = NetworkTimeMachine::frame(timeline,2);
        QVERIFY(frame.comparable);
        QCOMPARE(frame.added.size(), 1);
        QCOMPARE(frame.missing.size(), 1);
        QCOMPARE(frame.changed.size(), 1);
        const auto change = frame.changed.value(a.address.toIPv4Address());
        QVERIFY(change.ipChanged && change.hostnameChanged);
        QVERIFY(change.latencyDeltaMs.has_value());
        QCOMPARE(*change.latencyDeltaMs, 22.0);
        QCOMPARE(NetworkTimeMachine::devices(frame, MapReplayFilter::Missing).first().address, b.address);
        auto other = newer; other.request.interfaceIndex = 9;
        QVERIFY(!NetworkTimeMachine::frame({old,other},1).comparable);
    }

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
