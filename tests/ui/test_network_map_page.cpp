#include "network_map_page.h"

#include <QComboBox>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolButton>
#include <QSlider>
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <cmath>

class NetworkMapPageTests final : public QObject
{
    Q_OBJECT
private slots:
    void topologyModeShowsLogicalConnectionsInReplay()
    {
        QTemporaryDir directory;
        NetworkMapPage page(nullptr,directory.path());
        page.resize(1000,700);page.show();
        page.setScope(QHostAddress("192.168.1.0"),24);
        Device d;d.address=QHostAddress("192.168.1.2");
        page.upsertDevice(d);
        auto *mode=page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *view=page.findChild<QGraphicsView *>("NetworkMapView");
        QVERIFY(mode && view);
        const int index=mode->findText(QStringLiteral("Akıllı ağ topolojisi"));
        QVERIFY(index>=0);
        mode->setCurrentIndex(index);
        page.selectAddress(d.address.toString());
        QTRY_COMPARE(page.visibleDeviceCount(),1);
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        bool logical=false;
        for (auto *item:view->scene()->items())
            if (item->data(9).isValid() && item->data(9).toInt()==int(TopologyEvidence::Logical)) logical=true;
        QVERIFY(logical);
        HistoryEntry entry;entry.id="old-topology";entry.startedUtc=QDateTime::currentDateTimeUtc().addSecs(-10);
        entry.request.network=QHostAddress("192.168.1.0");entry.request.prefixLength=24;entry.devices={d};
        page.setHistory({entry});
        auto *timeline=page.findChild<QSlider *>("MapReplayTimeline");
        QVERIFY(timeline);
        timeline->setValue(0);
        page.selectAddress(d.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        for (auto *item:view->scene()->items())
            if (item->data(9).isValid()) QCOMPARE(item->data(9).toInt(),int(TopologyEvidence::Logical));
    }

    void physicalModeDisplaysAutomaticEstimateWithoutPersistingIt()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        PhysicalMap model;
        const auto floor=model.addFloor("Office");
        Device d; d.address=QHostAddress("192.168.1.2"); d.macAddress="aa:bb:cc:11:22:33";
        const auto writeJson=[&directory](const QString &name,const QJsonObject &object){
            QFile file(directory.filePath(name));
            const auto bytes=QJsonDocument(object).toJson();
            return file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size();
        };
        QVERIFY(writeJson("layout.json",model.toJson()));
        const QJsonObject feed{{"schema",1},{"floor",floor},
            {"measuredUtc",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
            {"widthMeters",10},{"heightMeters",10},
            {"anchors",QJsonArray{QJsonObject{{"id","a"},{"xMeters",0},{"yMeters",0}},
                QJsonObject{{"id","b"},{"xMeters",10},{"yMeters",0}},
                QJsonObject{{"id","c"},{"xMeters",0},{"yMeters",10}}}},
            {"observations",QJsonArray{QJsonObject{{"mac",d.macAddress},{"anchor","a"},{"distanceMeters",5}},
                QJsonObject{{"mac",d.macAddress},{"anchor","b"},{"distanceMeters",std::sqrt(65.0)}},
                QJsonObject{{"mac",d.macAddress},{"anchor","c"},{"distanceMeters",std::sqrt(45.0)}}}}};
        QVERIFY(writeJson("ranging.json",feed));
        NetworkMapPage page(nullptr,directory.path());
        page.resize(1000,700);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"),24);
        page.upsertDevice(d);
        auto *mode=page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *view=page.findChild<QGraphicsView *>("NetworkMapView");
        QVERIFY(mode && view);
        mode->setCurrentIndex(mode->findText(QStringLiteral("Fiziksel konum")));
        page.selectAddress(d.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        QTRY_VERIFY(view->scene()->selectedItems().first()->data(7).toBool());
        QFile file(directory.filePath("layout.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto restored=PhysicalMap::fromJson(QJsonDocument::fromJson(file.readAll()).object());
        QVERIFY(restored && !restored->location(d));
    }

    void physicalModeShowsOnlyExplicitLiveLocations()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        PhysicalMap model;
        const auto floor = model.addFloor("Office");
        Device d; d.address = QHostAddress("192.168.1.2"); d.macAddress = "aa:bb:cc:11:22:33";
        QVERIFY(model.place(d, floor, {0.5,0.5}, "Meeting room"));
        QFile file(directory.filePath("layout.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const auto bytes = QJsonDocument(model.toJson()).toJson();
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();

        NetworkMapPage page(nullptr,directory.path());
        page.resize(1150,800);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"),24);
        d.address = QHostAddress("192.168.1.20");
        page.upsertDevice(d);
        auto *mode = page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *floorSelector = page.findChild<QComboBox *>("MapFloorSelector");
        auto *view = page.findChild<QGraphicsView *>("NetworkMapView");
        auto *controls = page.findChild<QWidget *>("MapPhysicalControls");
        auto *slider = page.findChild<QSlider *>("MapReplayTimeline");
        QVERIFY(mode && floorSelector && view && controls && slider);
        QVERIFY(!controls->isVisible());
        const int index = mode->findText(QStringLiteral("Fiziksel konum"));
        QVERIFY(index >= 0);
        mode->setCurrentIndex(index);
        QVERIFY(controls->isVisible());
        QCOMPARE(floorSelector->currentText(),QStringLiteral("Office"));
        page.selectAddress(d.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        QTRY_VERIFY(view->scene()->selectedItems().first()->data(6).toBool());
        QVERIFY(view->scene()->selectedItems().first()->flags().testFlag(QGraphicsItem::ItemIsMovable));
        HistoryEntry entry; entry.id = "historical";
        entry.startedUtc = QDateTime::currentDateTimeUtc().addSecs(-10);
        entry.request.network = QHostAddress("192.168.1.0");
        entry.request.prefixLength = 24;
        entry.devices = {d};
        page.setHistory({entry});
        slider->setValue(0);
        page.selectAddress(d.address.toString());
        QVERIFY(!controls->isVisible());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty()
            && !view->scene()->selectedItems().first()->data(6).toBool());
        QVERIFY(!view->scene()->selectedItems().first()->flags().testFlag(QGraphicsItem::ItemIsMovable));
    }

    void deviceThumbnailsAndSecurityMode()
    {
        NetworkMapPage page;
        page.resize(1000, 700);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"), 24);
        Device d; d.address = QHostAddress("192.168.1.2"); d.hostname = "printer-1";
        page.upsertDevice(d);
        page.selectAddress(d.address.toString());
        auto *view = page.findChild<QGraphicsView *>("NetworkMapView");
        auto *layer = page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *trust = page.findChild<QPushButton *>("MapTrustDevice");
        QVERIFY(view && layer && trust);
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        QCOMPARE(view->scene()->selectedItems().first()->data(4).toInt(), int(MapDeviceKind::Printer));
        QVERIFY(!trust->isVisible());
        const int index = layer->findText(QStringLiteral("Cihaz ve güvenlik"));
        QVERIFY(index >= 0);
        layer->setCurrentIndex(index);
        QTRY_VERIFY(trust->isVisible());
        QVERIFY(!trust->isEnabled());
        QCOMPARE(view->scene()->selectedItems().first()->data(4).toInt(), int(MapDeviceKind::Printer));
        layer->setCurrentIndex(0);
        QTRY_VERIFY(!trust->isVisible());
    }

    void secondaryControlsAreProgressivelyDisclosed()
    {
        NetworkMapPage page;
        page.resize(900, 650);
        page.show();
        auto *filters = page.findChild<QPushButton *>("MapFiltersToggle");
        auto *filterPanel = page.findChild<QWidget *>("MapFilterPanel");
        auto *history = page.findChild<QPushButton *>("MapHistoryToggle");
        auto *slider = page.findChild<QSlider *>("MapReplayTimeline");
        auto *legend = page.findChild<QLabel *>("MapPerformanceLegend");
        auto *layer = page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *status = page.findChild<QComboBox *>("MapStatus");
        QVERIFY(filters && filterPanel && history && slider && legend && layer && status);
        QVERIFY(!filterPanel->isVisible() && !slider->isVisible() && !legend->isVisible());
        filters->click();
        QVERIFY(filterPanel->isVisible());
        status->setCurrentIndex(1);
        filters->click();
        QVERIFY(!filterPanel->isVisible());
        QCOMPARE(status->currentIndex(), 1);
        QCOMPARE(filters->text(), QStringLiteral("Filtreler (1)"));
        auto *more = page.findChild<QToolButton *>("MapMore");
        QVERIFY(more && more->menu());
        history->click();
        QVERIFY(slider->isVisible());
        HistoryEntry entry; entry.id = "snapshot";
        entry.startedUtc = QDateTime::currentDateTimeUtc();
        page.setHistory({entry});
        slider->setValue(0);
        QVERIFY(history->isChecked());
        history->click();
        QCOMPARE(slider->value(), slider->maximum());
        QVERIFY(!slider->isVisible());
        layer->setCurrentIndex(layer->findData(int(MapPerformanceLayer::Latency)));
        QVERIFY(legend->isVisible());
        layer->setCurrentIndex(0);
        QVERIFY(!legend->isVisible());
    }

    void replayIsIndependentFromLiveInventory()
    {
        NetworkMapPage page;
        page.resize(1150, 900);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"), 24);
        HistoryEntry a;
        a.id = "a"; a.startedUtc = QDateTime::currentDateTimeUtc().addSecs(-20);
        a.request.network = QHostAddress("192.168.1.0");
        a.request.prefixLength = 24;
        a.report.totalTargets = a.report.completedTargets = 254;
        Device old; old.address = QHostAddress("192.168.1.2");
        a.devices = {old};
        auto b = a; b.id = "b"; b.startedUtc = a.startedUtc.addSecs(10);
        Device newer; newer.address = QHostAddress("192.168.1.3");
        b.devices = {newer};
        page.setHistory({b,a});
        Device live; live.address = QHostAddress("192.168.1.4");
        page.upsertDevice(live);
        auto *slider = page.findChild<QSlider *>("MapReplayTimeline");
        auto *filter = page.findChild<QComboBox *>("MapReplayFilter");
        auto *view = page.findChild<QGraphicsView *>("NetworkMapView");
        QVERIFY(slider && filter && view);
        QCOMPARE(slider->maximum(), 2);
        QCOMPARE(slider->value(), 2);
        slider->setValue(1);
        filter->setCurrentIndex(filter->findData(int(MapReplayFilter::Missing)));
        page.selectAddress(old.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty());
        QCOMPARE(view->scene()->selectedItems().first()->data(0).toString(), old.address.toString());
        QSignalSpy open(&page, &NetworkMapPage::openDeviceRequested);
        for (auto *button : page.findChildren<QPushButton *>())
            if (button->text() == QStringLiteral("Cihaz ayrıntılarını aç")) QVERIFY(!button->isEnabled());
        page.clearDevices();
        page.upsertDevice(live);
        QTRY_COMPARE(page.selectedAddress(), old.address.toString());
        slider->setValue(slider->maximum());
        page.selectAddress(live.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty()
            && view->scene()->selectedItems().first()->data(0).toString() == live.address.toString());
        QCOMPARE(open.count(), 0);
        page.setHistory({});
        QCOMPARE(slider->maximum(), 0);
    }

    void performanceLayerUsesObservedValues()
    {
        NetworkMapPage page;
        page.resize(1150, 800);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"), 24);
        Device d; d.address = QHostAddress("192.168.1.2");
        d.latencyMs = 120;
        page.upsertDevice(d);
        QTRY_COMPARE(page.visibleDeviceCount(), 1);
        auto *layer = page.findChild<QComboBox *>("MapPerformanceLayer");
        auto *view = page.findChild<QGraphicsView *>("NetworkMapView");
        auto *legend = page.findChild<QLabel *>("MapPerformanceLegend");
        QVERIFY(layer && view && legend);
        page.selectAddress(d.address.toString());
        QTRY_COMPARE(view->scene()->selectedItems().size(), 1);
        layer->setCurrentIndex(layer->findData(int(MapPerformanceLayer::Latency)));
        QTRY_COMPARE(view->scene()->selectedItems().first()->data(2).toInt(), int(MapHeatLevel::Poor));
        QCOMPARE(view->scene()->selectedItems().first()->data(1).toString(), QStringLiteral("120.0 ms"));
        QCOMPARE(layer->findData(int(MapPerformanceLayer::PacketLoss)), -1);
        d.latencyMs.reset();
        page.upsertDevice(d);
        QTRY_COMPARE(view->scene()->selectedItems().first()->data(2).toInt(), int(MapHeatLevel::Unknown));
        QCOMPARE(view->scene()->selectedItems().first()->data(1).toString(), QStringLiteral("Ölçüm yok"));
        QCOMPARE(page.selectedAddress(), d.address.toString());
    }

    void liveObservationsSelectionAndFiltering()
    {
        NetworkMapPage page;
        page.resize(1150, 800);
        page.show();
        page.setScope(QHostAddress("192.168.0.0"), 20, {"192.168.1.2"});
        Device a; a.address = QHostAddress("192.168.1.2"); a.hostname = "workstation";
        a.reachability = DeviceReachability::Reachable;
        Device b; b.address = QHostAddress("192.168.2.3"); b.hostname = "nas";
        Device outside; outside.address = QHostAddress("10.0.0.1");
        page.upsertDevice(a);
        page.upsertDevice(b);
        page.upsertDevice(outside);
        QTRY_COMPARE(page.visibleDeviceCount(), 2);
        auto *view = page.findChild<QGraphicsView *>("NetworkMapView");
        QVERIFY(view);
        auto *search = page.findChild<QLineEdit *>("MapSearch");
        auto *status = page.findChild<QComboBox *>("MapStatus");
        auto *group = page.findChild<QComboBox *>("MapGroup");
        QVERIFY(search && status && group);
        QCOMPARE(group->count(), 3);
        page.selectAddress(a.address.toString());
        QTRY_COMPARE(view->scene()->selectedItems().size(), 1);
        auto *inspector = page.findChild<QWidget *>("MapInspector");
        auto *dismiss = page.findChild<QPushButton *>("MapDismissSelection");
        QVERIFY(inspector && dismiss && inspector->isVisible());
        dismiss->click();
        QTRY_VERIFY(!inspector->isVisible());
        page.selectAddress(a.address.toString());
        QTRY_COMPARE(view->scene()->selectedItems().size(), 1);
        QCOMPARE(view->scene()->selectedItems().first()->data(0).toString(), a.address.toString());
        search->setText("nas");
        QTest::keyClick(search, Qt::Key_Return);
        QTRY_COMPARE(page.selectedAddress(), b.address.toString());
        search->clear();
        QTRY_COMPARE(page.visibleDeviceCount(), 2);
        page.selectAddress(a.address.toString());
        QTRY_VERIFY(!view->scene()->selectedItems().isEmpty()
            && view->scene()->selectedItems().first()->data(0).toString() == a.address.toString());
        const qreal before = view->transform().m11();
        a.hostname = "updated";
        page.upsertDevice(a);
        QTest::qWait(200);
        QCOMPARE(page.visibleDeviceCount(), 2);
        QCOMPARE(page.selectedAddress(), a.address.toString());
        QCOMPARE(view->transform().m11(), before);
        QSignalSpy open(&page, &NetworkMapPage::openDeviceRequested);
        for (auto *button : page.findChildren<QPushButton *>())
            if (button->text() == QStringLiteral("Cihaz ayrıntılarını aç"))
                button->click();
        QCOMPARE(open.count(), 1);
        QCOMPARE(open.takeFirst().at(0).toString(), a.address.toString());
        status->setCurrentIndex(2);
        QTRY_COMPARE(page.visibleDeviceCount(), 1);
        QCOMPARE(page.selectedAddress(), QString());
        search->setText("not present");
        QTRY_COMPARE(page.visibleDeviceCount(), 0);
        search->clear();
        status->setCurrentIndex(0);
        QTRY_COMPARE(page.visibleDeviceCount(), 2);
        group->setCurrentIndex(group->findData(QStringLiteral("192.168.2.0/24")));
        QTRY_COMPARE(page.visibleDeviceCount(), 1);
        page.clearDevices();
        QTRY_COMPARE(page.visibleDeviceCount(), 0);
        QCOMPARE(group->count(), 1);
    }

    void removesRetiredLiveAddressAndClearsSelection()
    {
        NetworkMapPage page;
        page.resize(1000, 700);
        page.show();
        page.setScope(QHostAddress("192.168.1.0"), 24);
        Device device;
        device.address = QHostAddress("192.168.1.25");
        page.upsertDevice(device);
        QTRY_COMPARE(page.visibleDeviceCount(), 1);
        page.selectAddress(device.address.toString());
        QTRY_COMPARE(page.selectedAddress(), device.address.toString());

        page.removeDevice(device.address);

        QTRY_COMPARE(page.visibleDeviceCount(), 0);
        QCOMPARE(page.selectedAddress(), QString());
    }

    void deferredUpdatesAppearWhenPageIsShown()
    {
        NetworkMapPage page;
        page.setScope(QHostAddress("192.168.1.0"), 24);
        Device device; device.address = QHostAddress("192.168.1.10");
        page.upsertDevice(device);
        QCOMPARE(page.visibleDeviceCount(), 0);
        page.show();
        QTRY_COMPARE(page.visibleDeviceCount(), 1);
    }
};

QTEST_MAIN(NetworkMapPageTests)
#include "test_network_map_page.moc"
