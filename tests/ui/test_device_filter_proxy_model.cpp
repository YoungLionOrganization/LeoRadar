#include "device_filter_proxy_model.h"

#include <QtTest>
#include <QStandardItemModel>

class DeviceFilterProxyModelTests final : public QObject
{
    Q_OBJECT

private slots:
    void sortsIpv4AddressesNumerically()
    {
        QStandardItemModel source(0, 3);
        source.setHorizontalHeaderLabels({"Status", "IP", "Hostname"});
        source.appendRow({new QStandardItem("Çevrimiçi"),
                          new QStandardItem("192.168.1.10"),
                          new QStandardItem("device-10")});
        source.appendRow({new QStandardItem("Bilinmiyor"),
                          new QStandardItem("192.168.1.2"),
                          new QStandardItem("device-2")});
        source.appendRow({new QStandardItem("Çevrimiçi"),
                          new QStandardItem("192.168.1.1"),
                          new QStandardItem("device-1")});

        DeviceFilterProxyModel proxy;
        proxy.setSourceModel(&source);
        proxy.sort(1, Qt::AscendingOrder);

        QCOMPARE(proxy.index(0, 1).data().toString(), QString("192.168.1.1"));
        QCOMPARE(proxy.index(1, 1).data().toString(), QString("192.168.1.2"));
        QCOMPARE(proxy.index(2, 1).data().toString(), QString("192.168.1.10"));
    }

    void filtersByStatusAndSearchesAllColumnsCaseInsensitively()
    {
        QStandardItemModel source(0, 3);
        source.setHorizontalHeaderLabels({"Status", "IP", "Hostname"});
        source.appendRow({new QStandardItem("Çevrimiçi"),
                          new QStandardItem("192.168.1.10"),
                          new QStandardItem("Printer")});
        source.appendRow({new QStandardItem("Bilinmiyor"),
                          new QStandardItem("192.168.1.2"),
                          new QStandardItem("Office-Laptop")});

        DeviceFilterProxyModel proxy;
        proxy.setSourceModel(&source);
        proxy.setStatusFilter("Bilinmiyor");
        QCOMPARE(proxy.rowCount(), 1);
        proxy.setSearchText("OFFICE");
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("Office-Laptop"));
        proxy.setSearchText("missing");
        QCOMPARE(proxy.rowCount(), 0);
    }
};

QTEST_MAIN(DeviceFilterProxyModelTests)
#include "test_device_filter_proxy_model.moc"
