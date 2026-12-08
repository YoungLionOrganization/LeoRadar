#include "pages/devices_page.h"
#include "device_filter_proxy_model.h"
#include "device_details_widget.h"
#include <QSignalSpy>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QtTest>
class DevicesPageTests final : public QObject {
    Q_OBJECT
private slots:
    void startsEmpty() {
        DevicesPage page;
        QCOMPARE(page.sourceModel()->rowCount(), 0);
        QCOMPARE(page.proxyModel()->rowCount(), 0);
        QCOMPARE(page.countLabel()->text(), "0 cihaz");
    }
    void filtersAndSortsDevices() {
        DevicesPage page;
        Device a; a.address=QHostAddress("192.168.1.10"); a.hostname="Printer"; a.reachability=DeviceReachability::Reachable;
        Device b; b.address=QHostAddress("192.168.1.2"); b.hostname="Office-Laptop"; b.reachability=DeviceReachability::Unknown;
        page.upsertDevice(a); page.upsertDevice(b);
        QCOMPARE(page.sourceModel()->rowCount(),2);
        page.proxyModel()->sort(1,Qt::AscendingOrder);
        QCOMPARE(page.proxyModel()->index(0,1).data().toString(),"192.168.1.2");
        page.statusFilter()->setCurrentIndex(2);
        QCOMPARE(page.proxyModel()->rowCount(),1);
        page.searchEdit()->setText("OFFICE");
        QCOMPARE(page.proxyModel()->rowCount(),1);
        page.searchEdit()->setText("missing");
        QCOMPARE(page.proxyModel()->rowCount(),0);
        QCOMPARE(page.countLabel()->text(),"0 / 2 cihaz");
    }
    void filtersMissedAndSortsNumericLatency() {
        DevicesPage page;
        Device d;
        d.reachability = DeviceReachability::Reachable;
        d.address = QHostAddress("192.168.1.2"); d.latencyMs = 2.0; page.upsertDevice(d);
        d.address = QHostAddress("192.168.1.10"); d.latencyMs = 10.0; page.upsertDevice(d);
        d.address = QHostAddress("192.168.1.100"); d.latencyMs = 100.0;
        d.notObservedInLatestScan = true; page.upsertDevice(d);
        d.address = QHostAddress("192.168.1.3"); d.latencyMs.reset();
        d.notObservedInLatestScan = false; d.reachability = DeviceReachability::Unknown; page.upsertDevice(d);
        auto *proxy = page.proxyModel();
        proxy->sort(5, Qt::AscendingOrder);
        QCOMPARE(proxy->index(0,1).data().toString(), "192.168.1.2");
        QCOMPARE(proxy->index(1,1).data().toString(), "192.168.1.10");
        QCOMPARE(proxy->index(2,1).data().toString(), "192.168.1.100");
        QCOMPARE(proxy->index(3,1).data().toString(), "192.168.1.3");
        proxy->sort(5, Qt::DescendingOrder);
        QCOMPARE(proxy->index(0,1).data().toString(), "192.168.1.100");
        QCOMPARE(proxy->index(3,1).data().toString(), "192.168.1.3");
        page.statusFilter()->setCurrentIndex(3);
        QCOMPARE(proxy->rowCount(), 1);
        QCOMPARE(proxy->index(0,1).data().toString(), "192.168.1.100");
        page.statusFilter()->setCurrentIndex(1);
        QCOMPARE(proxy->rowCount(), 2);
        page.statusFilter()->setCurrentIndex(2);
        QCOMPARE(proxy->rowCount(), 1);
        QCOMPARE(proxy->index(0,1).data().toString(), "192.168.1.3");
    }
    void emitsSelectionAndUpdatesDetails() {
        DevicesPage page;
        QSignalSpy spy(&page, &DevicesPage::deviceSelectionChanged);
        Device d; d.address=QHostAddress("192.168.1.44"); d.hostname="selected-host";
        d.reachability=DeviceReachability::Reachable;
        page.upsertDevice(d);
        QVERIFY(!spy.isEmpty());
        QCOMPARE(spy.last().at(0).toString(), "192.168.1.44");
        page.setSelectedDevice(&d);
        QCOMPARE(page.detailsWidget()->ipAddress(), "192.168.1.44");
    }
    void removesRetiredDeviceAndClearsItsSelection()
    {
        DevicesPage page;
        QSignalSpy selection(&page, &DevicesPage::deviceSelectionChanged);
        Device first;
        first.address = QHostAddress("192.168.1.40");
        first.hostname = "moved-device";
        Device second;
        second.address = QHostAddress("192.168.1.41");
        second.hostname = "other-device";
        page.upsertDevice(first);
        page.upsertDevice(second);
        QCOMPARE(page.sourceModel()->rowCount(), 2);
        QVERIFY(page.selectAddress(first.address.toString()));
        selection.clear();

        page.removeDevice(first.address.toString());

        QCOMPARE(page.sourceModel()->rowCount(), 1);
        QCOMPARE(page.sourceModel()->item(0, 1)->text(), second.address.toString());
        QVERIFY(page.detailsWidget()->ipAddress().isEmpty());
        QVERIFY(!selection.isEmpty());
        QCOMPARE(selection.last().constFirst().toString(), QString());
        page.removeDevice(first.address.toString());
        QCOMPARE(page.sourceModel()->rowCount(), 1);
    }

    void updatesExistingAndClears() {
        DevicesPage page;
        Device d; d.address=QHostAddress("192.168.1.25"); d.reachability=DeviceReachability::Unknown;
        page.upsertDevice(d); d.hostname="updated-host"; d.reachability=DeviceReachability::Reachable; page.upsertDevice(d);
        QCOMPARE(page.sourceModel()->rowCount(),1);
        QCOMPARE(page.sourceModel()->item(0,0)->text(),"Çevrimiçi");
        QCOMPARE(page.sourceModel()->item(0,2)->text(),"updated-host");
        page.clearDevices();
        QCOMPARE(page.sourceModel()->rowCount(),0);
        QCOMPARE(page.countLabel()->text(),"0 cihaz");
    }
};
QTEST_MAIN(DevicesPageTests)
#include "test_devices_page.moc"
