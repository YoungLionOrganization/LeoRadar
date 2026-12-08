#include "device_inventory_service.h"

#include <QSignalSpy>
#include <QtTest>

class DeviceInventoryServiceTests final : public QObject
{
    Q_OBJECT

private slots:
    void mergesAndPublishesUpdatedDevice()
    {
        DeviceInventoryService service;
        QString error;
        int updates = 0;
        int countNotifications = 0;
        Device observed;
        connect(&service, &DeviceInventoryService::deviceUpdated, this,
                [&updates, &observed](const Device &device) {
                    ++updates;
                    observed = device;
                });
        connect(&service, &DeviceInventoryService::inventoryChanged, this,
                [&countNotifications](qsizetype count) {
                    QCOMPARE(count, qsizetype(1));
                    ++countNotifications;
                });

        DeviceObservation observation;
        observation.address = QHostAddress(QStringLiteral("192.0.2.25"));
        observation.method = DiscoveryMethod::Icmp;
        observation.hostname = QStringLiteral("edge-node");
        observation.reachable = true;

        QVERIFY(service.mergeObservation(observation, error));
        QVERIFY(error.isEmpty());
        QCOMPARE(updates, 1);
        QCOMPARE(countNotifications, 1);
        QCOMPARE(observed.hostname, QStringLiteral("edge-node"));
        QCOMPARE(service.size(), qsizetype(1));
    }

    void preservesExistingDataAcrossPartialObservations()
    {
        DeviceInventoryService service;
        QString error;
        DeviceObservation initial;
        initial.address = QHostAddress(QStringLiteral("192.0.2.26"));
        initial.method = DiscoveryMethod::Icmp;
        initial.hostname = QStringLiteral("known-host");
        initial.macAddress = QStringLiteral("02:11:22:33:44:55");
        initial.latencyMs = 3.5;
        initial.reachable = true;
        QVERIFY(service.mergeObservation(initial, error));

        DeviceObservation partial;
        partial.address = initial.address;
        partial.method = DiscoveryMethod::Arp;
        QVERIFY(service.mergeObservation(partial, error));

        const auto device = service.find(initial.address);
        QVERIFY(device.has_value());
        QCOMPARE(device->hostname, QStringLiteral("known-host"));
        QCOMPARE(device->macAddress, QStringLiteral("02:11:22:33:44:55"));
        QCOMPARE(device->latencyMs.value(), 3.5);
        QCOMPARE(device->reachability, DeviceReachability::Reachable);
        QCOMPARE(device->discoveryMethods.size(), 2);
    }

    void delayedReverseDnsEnrichesIdentityWithoutChangingLiveness()
    {
        DeviceInventoryService service;
        QString error;
        const auto observed = QDateTime::currentDateTimeUtc().addSecs(-60);
        DeviceObservation icmp;
        icmp.address = QHostAddress(QStringLiteral("192.0.2.30"));
        icmp.method = DiscoveryMethod::Icmp;
        icmp.reachable = true;
        icmp.latencyMs = 2.75;
        icmp.observedUtc = observed;
        QVERIFY(service.mergeObservation(icmp, error));

        Device retained;
        retained.address = icmp.address;
        retained.reachability = DeviceReachability::Reachable;
        retained.latencyMs = icmp.latencyMs;
        retained.lastObservedUtc = observed;
        service.publishDevice(retained);

        DeviceObservation dns;
        dns.address = icmp.address;
        dns.method = DiscoveryMethod::ReverseDns;
        dns.hostname = QStringLiteral("delayed-host.local");
        dns.observedUtc = observed.addSecs(45);
        QVERIFY(service.mergeObservation(dns, error));

        const auto device = service.find(icmp.address);
        QVERIFY(device.has_value());
        QCOMPARE(device->hostname, dns.hostname);
        QCOMPARE(device->hostnameObservedUtc, dns.observedUtc);
        QVERIFY(device->hostnameSource.has_value());
        QCOMPARE(*device->hostnameSource, DiscoveryMethod::ReverseDns);
        QCOMPARE(device->reachability, DeviceReachability::Reachable);
        QCOMPARE(device->latencyMs.value(), 2.75);
        QCOMPARE(device->lastObservedUtc, observed);
    }

    void rejectsInvalidObservationWithoutPublishingOrMutating()
    {
        DeviceInventoryService service;
        QString error;
        DeviceObservation initial;
        initial.address = QHostAddress(QStringLiteral("192.0.2.27"));
        initial.method = DiscoveryMethod::Icmp;
        initial.hostname = QStringLiteral("trusted-host");
        QVERIFY(service.mergeObservation(initial, error));

        int updates = 0;
        connect(&service, &DeviceInventoryService::deviceUpdated, this,
                [&updates](const Device &) { ++updates; });

        DeviceObservation invalid;
        invalid.address = initial.address;
        invalid.method = DiscoveryMethod::Arp;
        invalid.hostname = QStringLiteral("corrupted-host");
        invalid.macAddress = QStringLiteral("invalid");
        QVERIFY(!service.mergeObservation(invalid, error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(updates, 0);

        const auto device = service.find(initial.address);
        QVERIFY(device.has_value());
        QCOMPARE(device->hostname, QStringLiteral("trusted-host"));
        QCOMPARE(device->macAddress, QString());
        QCOMPARE(service.size(), qsizetype(1));
    }

    void returnsIndependentSnapshotsAndOptionalLookups()
    {
        DeviceInventoryService service;
        QString error;
        DeviceObservation observation;
        observation.address = QHostAddress(QStringLiteral("192.0.2.28"));
        observation.hostname = QStringLiteral("snapshot-host");
        QVERIFY(service.mergeObservation(observation, error));

        const QVector<Device> snapshot = service.snapshot();
        QCOMPARE(snapshot.size(), 1);
        QCOMPARE(snapshot.constFirst().hostname, QStringLiteral("snapshot-host"));
        QVERIFY(!service.find(QHostAddress(QStringLiteral("192.0.2.99"))).has_value());
        QVERIFY(!service.find(QHostAddress(QStringLiteral("2001:db8::1"))).has_value());
    }

    void removeDevicePublishesRemovalAndUpdatesInventoryCount()
    {
        DeviceInventoryService service;
        QString error;
        DeviceObservation first;
        first.address = QHostAddress(QStringLiteral("192.0.2.31"));
        first.method = DiscoveryMethod::Arp;
        first.macAddress = QStringLiteral("02:11:22:33:44:77");
        DeviceObservation second = first;
        second.address = QHostAddress(QStringLiteral("192.0.2.32"));
        second.macAddress = QStringLiteral("02:11:22:33:44:78");
        QVERIFY(service.mergeObservation(first, error));
        QVERIFY(service.mergeObservation(second, error));

        QSignalSpy removed(&service, &DeviceInventoryService::deviceRemoved);
        QSignalSpy changed(&service, &DeviceInventoryService::inventoryChanged);
        QVERIFY(service.removeDevice(first.address));
        QCOMPARE(removed.size(), 1);
        QCOMPARE(removed.constFirst().constFirst().value<QHostAddress>(), first.address);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.constFirst().constFirst().toLongLong(), qint64(1));
        QVERIFY(!service.find(first.address).has_value());
        QVERIFY(service.find(second.address).has_value());
        QVERIFY(!service.removeDevice(first.address));
        QCOMPARE(removed.size(), 1);
    }

    void clearPublishesResetAndRetainsEmptyState()
    {
        DeviceInventoryService service;
        QString error;
        DeviceObservation observation;
        observation.address = QHostAddress(QStringLiteral("192.0.2.29"));
        QVERIFY(service.mergeObservation(observation, error));

        int cleared = 0;
        int countNotifications = 0;
        connect(&service, &DeviceInventoryService::inventoryCleared, this,
                [&cleared] { ++cleared; });
        connect(&service, &DeviceInventoryService::inventoryChanged, this,
                [&countNotifications](qsizetype count) {
                    QCOMPARE(count, qsizetype(0));
                    ++countNotifications;
                });

        service.clear();
        QVERIFY(service.isEmpty());
        QCOMPARE(service.size(), qsizetype(0));
        QCOMPARE(cleared, 1);
        QCOMPARE(countNotifications, 1);
    }
};

QTEST_GUILESS_MAIN(DeviceInventoryServiceTests)
#include "test_device_inventory_service.moc"
