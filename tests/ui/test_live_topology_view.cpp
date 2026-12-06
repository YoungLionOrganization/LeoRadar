#include "live_topology_view.h"
#include "../../src/ui/widgets/younglion_icons.h"
#include <QPixmapCache>

#include <QNetworkInterface>
#include <QGuiApplication>
#include <QLineF>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QTest>
#include <algorithm>
#include <QSignalSpy>
#include <QtTest>

class LiveTopologyViewTests final : public QObject
{
    Q_OBJECT

private slots:
    void deviceIconsReuseSharedPixmapCache()
    {
        const auto first=youngLionIcon("devices/smartphone",QColor("#AABBCC"));
        QVERIFY(!first.isNull());
        QPixmap cached;
        QVERIFY(QPixmapCache::find("leoradar:younglion:devices/smartphone:#aabbcc:2",&cached));
        QCOMPARE(cached.devicePixelRatio(),2.0);
        const auto second=youngLionIcon("devices/smartphone",QColor("#AABBCC"));
        QVERIFY(!second.isNull());
        QPixmap reused;
        QVERIFY(QPixmapCache::find("leoradar:younglion:devices/smartphone:#aabbcc:2",&reused));
        QCOMPARE(cached.cacheKey(),reused.cacheKey());
    }

    void animatedRadarAndDiscoveryPulseRespectVisibility()
    {
        LiveTopologyView view;
        view.resize(720,520);
        view.show();
        Device device;
        device.address=QHostAddress("192.168.15.10");
        device.reachability=DeviceReachability::Reachable;
        view.setSnapshot({device}, QHostAddress("192.168.15.0"),24,0,{},true);
        QGraphicsItem *sweep=nullptr;
        QGraphicsItem *pulse=nullptr;
        for (auto *item:view.scene()->items()) {
            if (item->data(10).toString()=="radar-sweep") sweep=item;
            if (item->data(10).toString()=="device-pulse") pulse=item;
        }
        QVERIFY(sweep && pulse);
        QVERIFY(sweep->isVisible());
        QVERIFY(pulse->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!pulse->isVisible(),1500);
        view.setAnimationEnabled(false);
        QVERIFY(!sweep->isVisible());
        view.setAnimationEnabled(true);
        QVERIFY(sweep->isVisible());
        view.hide();
        QVERIFY(!sweep->isVisible());
    }

    void visualStylesPreserveDeviceSelectionAndRespectClassic()
    {
        LiveTopologyView view;
        view.resize(720,520); view.show();
        Device device;device.address=QHostAddress("192.168.15.10");
        device.reachability=DeviceReachability::Reachable;
        view.setSnapshot({device},QHostAddress("192.168.15.0"),24,0,{},true);
        view.selectDevice(device.address.toString());
        for (auto style:{TopologyStyle::NeuralMesh,TopologyStyle::AuroraDepth,TopologyStyle::Classic,TopologyStyle::RadarPulse}) {
            auto options=view.visualOptions();options.style=style;options.speed=999;options.fps=17;
            view.setVisualOptions(options);
            QCOMPARE(view.selectedDevice(),device.address.toString());
            QCOMPARE(view.visualOptions().speed,200);
            QCOMPARE(view.visualOptions().fps,0);
            for (auto *item:view.scene()->items())
                if (item->data(10).toString()=="radar-sweep")
                    QCOMPARE(item->isVisible(),style==TopologyStyle::RadarPulse);
        }
        view.setAnimationEnabled(false);
        QGraphicsItem *node=nullptr;
        for (auto *item:view.scene()->items()) if(item->data(0).toString()==device.address.toString()) node=item;
        QVERIFY(node);
        const auto position=node->pos();
        QTest::qWait(100);
        QCOMPARE(node->pos(),position);
    }

    void cpuRendererRemainsUsableWhenGpuIsUnavailable()
    {
        LiveTopologyView view;
        view.resize(600,500); view.show();
        auto options=view.visualOptions();
        options.renderer=TopologyRenderer::OpenGL;
        view.setVisualOptions(options);
        if (QGuiApplication::platformName().startsWith("offscreen")) {
            QVERIFY(!view.gpuViewportActive());
            QVERIFY(view.rendererStatus().contains("CPU"));
        }
        options.renderer=TopologyRenderer::Cpu;
        view.setVisualOptions(options);
        QVERIFY(!view.gpuViewportActive());
    }

    void framePacingRespectsScreenAndLoad()
    {
        QCOMPARE(TopologyFramePacer::ceiling(60,144,true),60);
        QCOMPARE(TopologyFramePacer::ceiling(200,0,true),200);
        QCOMPARE(TopologyFramePacer::ceiling(200,0,false),10);
        QCOMPARE(TopologyFramePacer::interval(200),5);
        QCOMPARE(TopologyFramePacer::interval(144),7);
        TopologyFramePacer p;
        p.configure(200,true);
        QCOMPARE(p.target(),60);
        for (int i=0;i<3;++i) p.sample(1,17,true);
        QCOMPARE(p.target(),75);
        for (int i=0;i<2;++i) p.sample(20,24,true);
        QCOMPARE(p.target(),60);
        p.configure(30,false);
        QCOMPARE(p.target(),30);
        p.sample(100,100,true);
        QCOMPARE(p.target(),30);
        p.configure(10,true);
        QCOMPARE(p.target(),10);
    }

    void radarSweepCoversDeviceOrbit()
    {
        LiveTopologyView view;
        view.resize(720,520);view.show();
        Device device;device.address=QHostAddress("192.168.18.10");
        device.reachability=DeviceReachability::Reachable;
        view.setSnapshot({device},QHostAddress("192.168.18.0"),24,0,{},true);
        QGraphicsItem *sweep=nullptr,*node=nullptr;
        for(auto *item:view.scene()->items()) {
            if(item->data(10).toString()=="radar-sweep") sweep=item;
            if(item->data(0).toString()==device.address.toString()) node=item;
        }
        QVERIFY(sweep&&node);
        QVERIFY(sweep->scale()>1.0);
        QVERIFY(sweep->scale()*155.0>QLineF(QPointF(),node->pos()).length());
    }

    void orbitalMotionKeepsCachedPathAndEndpointAligned()
    {
        LiveTopologyView view;
        view.resize(720,520); view.show();
        Device device;device.address=QHostAddress("192.168.15.10");
        device.reachability=DeviceReachability::Reachable;
        auto options=view.visualOptions();
        options.style=TopologyStyle::NeuralMesh;
        options.orbit=true;
        view.setVisualOptions(options);
        view.setSnapshot({device},QHostAddress("192.168.15.0"),24,0,{},true);
        QGraphicsItem *node=nullptr;
        QGraphicsPathItem *edge=nullptr;
        for (auto *item:view.scene()->items()) {
            if (item->data(0).toString()==device.address.toString()) node=item;
            if (item->zValue()==-1 && item->parentItem()==nullptr)
                edge=qgraphicsitem_cast<QGraphicsPathItem *>(item);
        }
        QVERIFY(node&&edge);
        const auto path=edge->path();
        const auto original=node->pos();
        QTRY_VERIFY(node->pos()!=original);
        QCOMPARE(edge->path(),path);
        QVERIFY(QLineF(edge->mapToScene(path.currentPosition()),node->scenePos()).length()<0.01);
        view.setAnimationEnabled(false);
        QCOMPARE(edge->rotation(),0.0);
        QVERIFY(QLineF(edge->mapToScene(path.currentPosition()),node->scenePos()).length()<0.01);
    }

    void neuralMeshUsesOneContinuousSpokePerDevice()
    {
        LiveTopologyView view;
        Device first;first.address=QHostAddress("192.168.70.10");
        first.reachability=DeviceReachability::Reachable;
        Device second;second.address=QHostAddress("192.168.70.11");
        auto options=view.visualOptions();options.style=TopologyStyle::NeuralMesh;
        view.setVisualOptions(options);
        view.setSnapshot({first,second},QHostAddress("192.168.70.0"),24,0,{},false);
        int links=0;
        for (auto *item:view.scene()->items()) {
            if(item->parentItem() || item->zValue()!=-1)continue;
            auto *edge=qgraphicsitem_cast<QGraphicsPathItem *>(item);
            if (!edge) continue;
            ++links;
            QCOMPARE(edge->path().elementCount(),7);
            QVERIFY(edge->path().elementAt(0).isMoveTo());
            QVERIFY(QLineF(QPointF(),edge->path().currentPosition()).length()>100);
        }
        QCOMPARE(links,2);
        view.setAnimationEnabled(false);
        QCOMPARE(view.animationTargetFps(),0);
    }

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
        QVERIFY(view.summary().contains(QStringLiteral("2 cihaz")));
        QVERIFY(view.summary().contains(QStringLiteral("1 erişilebilir")));
        QVERIFY(view.summary().contains(QStringLiteral("1 doğrulanmadı")));
        QCOMPARE(view.selectedDevice(), QString());
    }

    void doesNotShowInventoryWithoutAValidScope()
    {
        LiveTopologyView view;
        Device device;
        device.address = QHostAddress(QStringLiteral("192.168.40.10"));
        device.reachability = DeviceReachability::Reachable;
        view.setSnapshot({device}, QHostAddress(), -1, 0, {}, false);
        QVERIFY(view.summary().contains(QStringLiteral("Bu kapsamda cihaz bulunamadı")));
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

    void leftClickSelectsNodeAndUnverifiedFilterHidesUnknownDevices()
    {
        LiveTopologyView view;
        view.resize(720, 520);
        view.show();

        Device online;
        online.address = QHostAddress(QStringLiteral("192.168.50.10"));
        online.reachability = DeviceReachability::Reachable;
        Device unverified;
        unverified.address = QHostAddress(QStringLiteral("192.168.50.11"));
        unverified.reachability = DeviceReachability::Unknown;
        view.setSnapshot({online, unverified}, QHostAddress(QStringLiteral("192.168.50.0")),
                         24, 0, {}, true);

        QGraphicsItem *onlineNode = nullptr;
        QGraphicsItem *unknownNode = nullptr;
        for (auto *item : view.scene()->items()) {
            if (item->data(0).toString() == online.address.toString()) onlineNode = item;
            if (item->data(0).toString() == unverified.address.toString()) unknownNode = item;
        }
        QVERIFY(onlineNode);
        QVERIFY(unknownNode);
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier,
                          view.mapFromScene(onlineNode->scenePos()));
        QCOMPARE(view.selectedDevice(), online.address.toString());

        view.setShowUnverified(false);
        QVERIFY(!unknownNode->isVisible());
        QVERIFY(onlineNode->isVisible());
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
                return item->toolTip().contains(QStringLiteral("seçili arayüz"));
            });
        QVERIFY(gatewayEvidence);
    }

    void keyboardNavigationSkipsHiddenUnverifiedDevices()
    {
        LiveTopologyView view;
        view.resize(720, 520);
        view.show();

        Device online;
        online.address = QHostAddress(QStringLiteral("192.168.70.10"));
        online.reachability = DeviceReachability::Reachable;
        Device unverified;
        unverified.address = QHostAddress(QStringLiteral("192.168.70.11"));
        unverified.reachability = DeviceReachability::Unknown;

        view.setSnapshot({online, unverified}, QHostAddress(QStringLiteral("192.168.70.0")),
                         24, 0, {}, true);
        view.setShowUnverified(false);
        view.selectDevice(online.address.toString());
        view.setFocus();
        QTest::keyClick(&view, Qt::Key_Right);

        QCOMPARE(view.selectedDevice(), online.address.toString());
    }

    void usesOnlyTheSelectedInterfaceGateway()
    {
        const auto interfaces = QNetworkInterface::allInterfaces();
        auto it = std::find_if(interfaces.cbegin(), interfaces.cend(),
            [](const QNetworkInterface &iface) { return iface.isValid() && iface.index() > 0; });
        if (it == interfaces.cend())
            QSKIP("No network interface is available in this test environment.");

        LiveTopologyView view;
        const QVector<TopologyRoute> routes{
            {QHostAddress(QStringLiteral("192.168.60.1")), it->name(), 10},
            {QHostAddress(QStringLiteral("192.168.60.2")), QStringLiteral("unselected-interface"), 1}
        };
        view.setSnapshot({}, QHostAddress(QStringLiteral("192.168.60.0")), 24,
                         it->index(), routes, false);

        const auto items = view.scene()->items();
        const bool selectedGatewayEvidence = std::any_of(items.cbegin(), items.cend(),
            [](QGraphicsItem *item) {
                return item->toolTip().contains(QStringLiteral("Ağ geçidi seçili arayüz"));
            });
        const bool multipleGatewayEvidence = std::any_of(items.cbegin(), items.cend(),
            [](QGraphicsItem *item) {
                return item->toolTip().contains(QStringLiteral("birden fazla kullanılabilir ağ geçidi"));
            });
        QVERIFY(selectedGatewayEvidence);
        QVERIFY(!multipleGatewayEvidence);
    }

    void doesNotCollapseMultipleGatewaysOnTheSelectedInterface()
    {
        const auto interfaces = QNetworkInterface::allInterfaces();
        auto it = std::find_if(interfaces.cbegin(), interfaces.cend(),
            [](const QNetworkInterface &iface) { return iface.isValid() && iface.index() > 0; });
        if (it == interfaces.cend())
            QSKIP("No network interface is available in this test environment.");

        LiveTopologyView view;
        const QVector<TopologyRoute> routes{
            {QHostAddress(QStringLiteral("192.168.60.1")), it->name(), 10},
            {QHostAddress(QStringLiteral("192.168.60.254")), it->name(), 20}
        };
        view.setSnapshot({}, QHostAddress(QStringLiteral("192.168.60.0")), 24,
                         it->index(), routes, false);

        const auto items = view.scene()->items();
        const bool multipleGatewayEvidence = std::any_of(items.cbegin(), items.cend(),
            [](QGraphicsItem *item) {
                return item->toolTip().contains(QStringLiteral("birden fazla kullanılabilir ağ geçidi"));
            });
        QVERIFY(multipleGatewayEvidence);
    }
};

QTEST_MAIN(LiveTopologyViewTests)
#include "test_live_topology_view.moc"
