#include "device.h"

#include <QtTest>

#include <limits>

class DeviceRegistryTests final : public QObject
{
    Q_OBJECT

private slots:
    void mergesObservationsByIpv4Address()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation icmp;
        icmp.address = QHostAddress("192.168.1.20");
        icmp.method = DiscoveryMethod::Icmp;
        icmp.hostname = "workstation";
        icmp.latencyMs = 4.25;
        icmp.reachable = true;
        QVERIFY(registry.merge(icmp, error));
        QVERIFY(error.isEmpty());

        DeviceObservation neighbor;
        neighbor.address = icmp.address;
        neighbor.method = DiscoveryMethod::Arp;
        neighbor.macAddress = "AA-BB-CC-DD-EE-01";
        QVERIFY(registry.merge(neighbor, error));

        QCOMPARE(registry.size(), qsizetype(1));
        const Device *device = registry.find(icmp.address);
        QVERIFY(device);
        QCOMPARE(device->hostname, QString("workstation"));
        QCOMPARE(device->macAddress, QString("aa:bb:cc:dd:ee:01"));
        QVERIFY(device->latencyMs.has_value());
        QCOMPARE(*device->latencyMs, 4.25);
        QCOMPARE(device->reachability, DeviceReachability::Reachable);
        QCOMPARE(device->discoveryMethods.size(), 2);
        QVERIFY(device->discoveryMethods.contains(DiscoveryMethod::Icmp));
        QVERIFY(device->discoveryMethods.contains(DiscoveryMethod::Arp));
    }

    void missingFieldsDoNotEraseKnownInformation()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation known;
        known.address = QHostAddress("10.0.0.8");
        known.method = DiscoveryMethod::Icmp;
        known.hostname = "nas";
        known.macAddress = "02:11:22:33:44:55";
        known.latencyMs = 1.5;
        known.reachable = true;
        QVERIFY(registry.merge(known, error));

        DeviceObservation partial;
        partial.address = known.address;
        partial.method = DiscoveryMethod::ReverseDns;
        QVERIFY(registry.merge(partial, error));

        const Device *device = registry.find(known.address);
        QVERIFY(device);
        QCOMPARE(device->hostname, QString("nas"));
        QCOMPARE(device->macAddress, QString("02:11:22:33:44:55"));
        QVERIFY(device->latencyMs.has_value());
        QCOMPARE(*device->latencyMs, 1.5);
        QCOMPARE(device->reachability, DeviceReachability::Reachable);
    }

    void repeatedDiscoveryMethodsAreNotDuplicated()
    {
        DeviceRegistry registry;
        QString error;
        DeviceObservation observation;
        observation.address = QHostAddress("192.0.2.10");
        observation.method = DiscoveryMethod::Icmp;

        QVERIFY(registry.merge(observation, error));
        QVERIFY(registry.merge(observation, error));
        QCOMPARE(registry.find(observation.address)->discoveryMethods.size(), 1);
    }

    void reachableEvidenceCannotBeDowngraded()
    {
        DeviceRegistry registry;
        QString error;
        DeviceObservation reachable;
        reachable.address = QHostAddress("192.0.2.11");
        reachable.method = DiscoveryMethod::Icmp;
        reachable.reachable = true;
        QVERIFY(registry.merge(reachable, error));

        DeviceObservation unknown;
        unknown.address = reachable.address;
        unknown.method = DiscoveryMethod::Arp;
        QVERIFY(registry.merge(unknown, error));

        QCOMPARE(registry.find(reachable.address)->reachability,
                 DeviceReachability::Reachable);
    }

    void rejectsNonUnicastIpv4Addresses()
    {
        const QStringList invalidAddresses = {
            "2001:db8::1", "127.0.0.1", "224.0.0.1",
            "0.0.0.0", "255.255.255.255"
        };

        for (const QString &value : invalidAddresses) {
            DeviceRegistry registry;
            QString error;
            DeviceObservation observation;
            observation.address = QHostAddress(value);
            QVERIFY2(!registry.merge(observation, error), qPrintable(value));
            QVERIFY(!error.isEmpty());
            QVERIFY(registry.isEmpty());
        }
    }

    void rejectsInvalidMacAddresses()
    {
        const QStringList invalidMacs = {
            "not-a-mac", "00:11:22:33:44", "01:11:22:33:44:55",
            "00:00:00:00:00:00", "ff:ff:ff:ff:ff:ff"
        };

        for (const QString &value : invalidMacs) {
            DeviceRegistry registry;
            QString error;
            DeviceObservation observation;
            observation.address = QHostAddress("192.0.2.12");
            observation.macAddress = value;
            QVERIFY2(!registry.merge(observation, error), qPrintable(value));
            QVERIFY(!error.isEmpty());
            QVERIFY(registry.isEmpty());
        }
    }

    void staleNeighborCacheReadDoesNotRefreshIdentityAge()
    {
        DeviceRegistry registry;
        QString error;
        const QDateTime identityObserved = QDateTime::currentDateTimeUtc().addSecs(-3600);

        DeviceObservation known;
        known.address = QHostAddress("192.0.2.17");
        known.method = DiscoveryMethod::Arp;
        known.macAddress = "02:11:22:33:44:17";
        known.observedUtc = identityObserved;
        QVERIFY(registry.merge(known, error));

        DeviceObservation stale;
        stale.address = known.address;
        stale.method = DiscoveryMethod::Arp;
        stale.macAddress = known.macAddress;
        stale.observedUtc = QDateTime::currentDateTimeUtc();
        stale.neighborCacheReadUtc = stale.observedUtc;
        stale.neighborState = NeighborCacheState::Stale;
        QVERIFY(registry.merge(stale, error));

        const Device *device = registry.find(known.address);
        QVERIFY(device);
        QCOMPARE(device->macAddressObservedUtc, identityObserved);
        QCOMPARE(device->neighborCacheReadUtc, stale.neighborCacheReadUtc);
        QVERIFY(device->neighborState.has_value());
        QCOMPARE(*device->neighborState, NeighborCacheState::Stale);

        DeviceRegistry cacheOnlyRegistry;
        DeviceObservation cacheOnly = stale;
        cacheOnly.address = QHostAddress("192.0.2.18");
        QVERIFY(cacheOnlyRegistry.merge(cacheOnly, error));
        const Device *cacheOnlyDevice = cacheOnlyRegistry.find(cacheOnly.address);
        QVERIFY(cacheOnlyDevice);
        QVERIFY(!cacheOnlyDevice->macAddressObservedUtc.isValid());
        QCOMPARE(cacheOnlyDevice->neighborCacheReadUtc, cacheOnly.neighborCacheReadUtc);
    }

    void rejectsUnknownDiscoveryMethods()
    {
        DeviceRegistry registry;
        QString error;
        DeviceObservation observation;
        observation.address = QHostAddress("192.0.2.15");
        observation.method = static_cast<DiscoveryMethod>(999);

        QVERIFY(!registry.merge(observation, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(registry.isEmpty());
    }

    void rejectedObservationsDoNotMutateExistingDevices()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation initial;
        initial.address = QHostAddress("192.0.2.16");
        initial.method = DiscoveryMethod::Icmp;
        initial.hostname = "known-host";
        initial.macAddress = "02:11:22:33:44:55";
        initial.latencyMs = 2.5;
        initial.reachable = true;
        QVERIFY(registry.merge(initial, error));

        DeviceObservation invalid;
        invalid.address = initial.address;
        invalid.method = DiscoveryMethod::Arp;
        invalid.hostname = "corrupted-host";
        invalid.macAddress = "invalid";
        QVERIFY(!registry.merge(invalid, error));

        const Device *device = registry.find(initial.address);
        QVERIFY(device);
        QCOMPARE(device->hostname, QString("known-host"));
        QCOMPARE(device->macAddress, QString("02:11:22:33:44:55"));
        QVERIFY(device->latencyMs.has_value());
        QCOMPARE(*device->latencyMs, 2.5);
        QCOMPARE(device->reachability, DeviceReachability::Reachable);
        QCOMPARE(device->discoveryMethods.size(), 1);
    }

    void rejectsInvalidLatencyValues()
    {
        const QVector<double> invalidValues = {
            -1.0, std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()
        };

        for (const double value : invalidValues) {
            DeviceRegistry registry;
            QString error;
            DeviceObservation observation;
            observation.address = QHostAddress("192.0.2.13");
            observation.latencyMs = value;
            QVERIFY(!registry.merge(observation, error));
            QVERIFY(!error.isEmpty());
            QVERIFY(registry.isEmpty());
        }
    }

    void tracksLastObservationPerProvider()
    {
        DeviceRegistry registry;
        QString error;
        const QDateTime observed=QDateTime::currentDateTimeUtc().addSecs(-12);
        DeviceObservation observation;
        observation.address=QHostAddress("192.0.2.25");
        observation.method=DiscoveryMethod::Arp;
        observation.provider=DiscoveryProvider::ActiveArp;
        observation.observedUtc=observed;
        observation.reachable=true;
        QVERIFY(registry.merge(observation,error));
        const Device *device=registry.find(observation.address);
        QVERIFY(device);
        QCOMPARE(device->providerLastObservedUtc.value(DiscoveryProvider::ActiveArp),observed);

        DeviceObservation cache=observation;
        cache.provider=DiscoveryProvider::NeighborCache;
        cache.observedUtc=observed.addSecs(5);
        cache.reachable=false;
        cache.neighborCacheReadUtc=cache.observedUtc;
        cache.neighborState=NeighborCacheState::Stale;
        QVERIFY(registry.merge(cache,error));
        device=registry.find(observation.address);
        QCOMPARE(device->providerLastObservedUtc.value(DiscoveryProvider::ActiveArp),observed);
        QCOMPARE(device->providerLastObservedUtc.value(DiscoveryProvider::NeighborCache),cache.observedUtc);
    }

    void findAndSnapshotReturnIndependentRegistryData()
    {
        DeviceRegistry registry;
        QString error;
        DeviceObservation observation;
        observation.address = QHostAddress("192.0.2.14");
        observation.hostname = "router";
        QVERIFY(registry.merge(observation, error));

        const QVector<Device> snapshot = registry.snapshot();
        QCOMPARE(snapshot.size(), 1);
        QCOMPARE(snapshot.constFirst().hostname, QString("router"));
        QVERIFY(registry.find(QHostAddress("192.0.2.99")) == nullptr);
        QVERIFY(registry.find(QHostAddress("2001:db8::1")) == nullptr);

        registry.clear();
        QVERIFY(registry.isEmpty());
        QCOMPARE(registry.size(), qsizetype(0));
    }
};

QTEST_GUILESS_MAIN(DeviceRegistryTests)

#include "test_device.moc"
