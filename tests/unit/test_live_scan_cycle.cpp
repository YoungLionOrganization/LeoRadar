#include "live_scan_cycle.h"

#include <algorithm>
#include <QtTest>
class LiveScanTests final : public QObject {
    Q_OBJECT
private slots:
    void missingHostsLoseCurrentLatencyNotIdentity() {
        LiveScanCycle first;
        DeviceObservation obs;obs.address=QHostAddress("192.168.1.2");obs.reachable=true;
        obs.latencyMs=2.0;obs.macAddress="aa:bb:cc:11:22:33";
        const auto now=QDateTime::currentDateTimeUtc();
        QString error;
        QVERIFY(first.observe(obs,now,error));
        LiveScanCycle next;
        ScanReport report;report.totalTargets=254;report.completedTargets=254;
        const auto missed=next.missed(first.observations(),report);
        QCOMPARE(missed.size(),1);
        QVERIFY(missed.first().reachability==DeviceReachability::Unknown);
        QVERIFY(!missed.first().latencyMs);
        QVERIFY(missed.first().notObservedInLatestScan);
        QCOMPARE(missed.first().lastObservedUtc,now);
        QCOMPARE(missed.first().macAddress,obs.macAddress);
        QVERIFY(next.observations().isEmpty());
        report.cancelled=true;
        QVERIFY(next.missed(first.observations(),report).isEmpty());
        report.cancelled=false;report.completedTargets=1;
        QVERIFY(next.missed(first.observations(),report).isEmpty());
        report.completedTargets=254;report.error="failure";
        QVERIFY(next.missed(first.observations(),report).isEmpty());
    }
    void positiveArpObservationRetainsIdentityAndRefreshesLiveness()
    {
        const auto previousTime = QDateTime::currentDateTimeUtc().addSecs(-300);
        Device previous;
        previous.address = QHostAddress("192.168.1.22");
        previous.hostname = "workstation.local";
        previous.macAddress = "aa:bb:cc:11:22:22";
        previous.vendor = "Example Vendor";
        previous.latencyMs = 4.5;
        previous.discoveryMethods = {DiscoveryMethod::Icmp, DiscoveryMethod::Arp};
        previous.reachability = DeviceReachability::Reachable;
        previous.lastObservedUtc = previousTime;
        previous.hostnameObservedUtc = previousTime.addSecs(-30);
        previous.macAddressObservedUtc = previousTime.addSecs(-20);
        previous.vendorObservedUtc = previousTime.addSecs(-10);
        previous.hostnameSource = DiscoveryMethod::ReverseDns;
        previous.macAddressSource = DiscoveryMethod::Arp;
        previous.vendorSource = DiscoveryMethod::Arp;
        previous.notObservedInLatestScan = true;

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});

        DeviceObservation observation;
        observation.address = previous.address;
        observation.method = DiscoveryMethod::Arp;
        observation.reachable = true;
        const auto now = QDateTime::currentDateTimeUtc();
        QString error;
        QVERIFY(cycle.observe(observation, now, error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->hostname, previous.hostname);
        QCOMPARE(current->macAddress, previous.macAddress);
        QCOMPARE(current->vendor, previous.vendor);
        QVERIFY(current->discoveryMethods.contains(DiscoveryMethod::Icmp));
        QVERIFY(current->discoveryMethods.contains(DiscoveryMethod::Arp));
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        QVERIFY(!current->latencyMs);
        QCOMPARE(current->lastObservedUtc, now);
        QCOMPARE(current->hostnameObservedUtc, previous.hostnameObservedUtc);
        QCOMPARE(current->macAddressObservedUtc, previous.macAddressObservedUtc);
        QCOMPARE(current->vendorObservedUtc, previous.vendorObservedUtc);
        QVERIFY(current->hostnameSource.has_value());
        QVERIFY(previous.hostnameSource.has_value());
        QCOMPARE(*current->hostnameSource, *previous.hostnameSource);
        QVERIFY(current->macAddressSource.has_value());
        QVERIFY(previous.macAddressSource.has_value());
        QCOMPARE(*current->macAddressSource, *previous.macAddressSource);
        QVERIFY(current->vendorSource.has_value());
        QVERIFY(previous.vendorSource.has_value());
        QCOMPARE(*current->vendorSource, *previous.vendorSource);
        QVERIFY(!current->notObservedInLatestScan);

        ScanReport report;
        report.totalTargets = 254;
        report.completedTargets = 254;
        QVERIFY(cycle.missed({previous}, report).isEmpty());
    }

    void conflictingMacDoesNotInheritOldIdentity()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.23");
        previous.hostname = "old-host";
        previous.macAddress = "02:11:22:33:44:55";
        previous.vendor = "Old Vendor";
        previous.hostnameObservedUtc = QDateTime::currentDateTimeUtc().addSecs(-60);
        previous.macAddressObservedUtc = previous.hostnameObservedUtc;
        previous.vendorObservedUtc = previous.hostnameObservedUtc;
        previous.hostnameSource = DiscoveryMethod::ReverseDns;
        previous.macAddressSource = DiscoveryMethod::Arp;
        previous.vendorSource = DiscoveryMethod::Arp;

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});
        QString error;
        const auto now = QDateTime::currentDateTimeUtc();

        DeviceObservation icmp;
        icmp.address = previous.address;
        icmp.method = DiscoveryMethod::Icmp;
        icmp.reachable = true;
        QVERIFY(cycle.observe(icmp, now, error));
        QCOMPARE(cycle.find(previous.address)->hostname, previous.hostname);

        DeviceObservation changedMac;
        changedMac.address = previous.address;
        changedMac.method = DiscoveryMethod::Arp;
        changedMac.macAddress = "02:aa:bb:cc:dd:ee";
        changedMac.reachable = true;
        QVERIFY(cycle.observe(changedMac, now.addSecs(1), error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->macAddress, changedMac.macAddress);
        QVERIFY(current->hostname.isEmpty());
        QVERIFY(current->vendor.isEmpty());
        QVERIFY(current->macAddressSource.has_value());
        QCOMPARE(*current->macAddressSource, DiscoveryMethod::Arp);
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        QVERIFY(!current->latencyMs);

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        QVERIFY(cycle.movedAddresses({previous}, complete).isEmpty());
        QVERIFY(cycle.missed({previous}, complete).isEmpty());
        QCOMPARE(cycle.observations().size(), 1);
    }

    void movedMacRetiresOnlyUnobservedHistoricalIpAliases()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.30");
        previous.macAddress = "02:11:22:33:44:66";
        previous.hostname = "moving-host";
        previous.vendor = "Moving Vendor";
        previous.hostnameObservedUtc = QDateTime::currentDateTimeUtc().addSecs(-90);
        previous.macAddressObservedUtc = previous.hostnameObservedUtc;
        previous.vendorObservedUtc = previous.hostnameObservedUtc;
        previous.hostnameSource = DiscoveryMethod::ReverseDns;
        previous.macAddressSource = DiscoveryMethod::Arp;
        previous.vendorSource = DiscoveryMethod::Arp;

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});
        QString error;

        DeviceObservation firstCurrent;
        firstCurrent.address = QHostAddress("192.168.1.31");
        firstCurrent.method = DiscoveryMethod::Arp;
        firstCurrent.macAddress = previous.macAddress;
        firstCurrent.reachable = true;
        QVERIFY(cycle.observe(firstCurrent, QDateTime::currentDateTimeUtc(), error));

        DeviceObservation secondCurrent = firstCurrent;
        secondCurrent.address = QHostAddress("192.168.1.32");
        QVERIFY(cycle.observe(secondCurrent, QDateTime::currentDateTimeUtc(), error));

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        const auto moved = cycle.movedAddresses({previous}, complete);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(moved.constFirst(), previous.address);
        QVERIFY(cycle.missed({previous}, complete).isEmpty());
        ScanReport incomplete = complete;
        incomplete.completedTargets = 253;
        QVERIFY(cycle.movedAddresses({previous}, incomplete).isEmpty());
        QVERIFY(cycle.missed({previous}, incomplete).isEmpty());

        const auto current = cycle.observations();
        QCOMPARE(current.size(), 2);
        QVERIFY(cycle.find(firstCurrent.address));
        QVERIFY(cycle.find(secondCurrent.address));
        QVERIFY(!cycle.find(previous.address));
        QCOMPARE(cycle.find(firstCurrent.address)->hostname, previous.hostname);
        QCOMPARE(cycle.find(firstCurrent.address)->vendor, previous.vendor);
        QCOMPARE(cycle.find(firstCurrent.address)->hostnameObservedUtc,
                 previous.hostnameObservedUtc);
        QCOMPARE(cycle.find(firstCurrent.address)->macAddress, previous.macAddress);
        QCOMPARE(cycle.find(firstCurrent.address)->reachability, DeviceReachability::Reachable);
        QVERIFY(!cycle.find(firstCurrent.address)->latencyMs);

        // If the old address is also observed in this round, it is a
        // simultaneous current address and must not be retired as an alias.
        LiveScanCycle multiAddress;
        multiAddress.setPreviousInventory({previous});
        DeviceObservation oldAddress = firstCurrent;
        oldAddress.address = previous.address;
        QVERIFY(multiAddress.observe(oldAddress, QDateTime::currentDateTimeUtc(), error));
        QVERIFY(multiAddress.observe(firstCurrent, QDateTime::currentDateTimeUtc(), error));
        QVERIFY(multiAddress.movedAddresses({previous}, complete).isEmpty());
        QCOMPARE(multiAddress.observations().size(), 2);

        // The old IP may be reused by another device in the same round that
        // the original MAC moves elsewhere. Keep the new occupant and the
        // moved device, but transfer identity only to the matching MAC.
        LiveScanCycle reused;
        reused.setPreviousInventory({previous});
        DeviceObservation newOccupant;
        newOccupant.address = previous.address;
        newOccupant.method = DiscoveryMethod::Arp;
        newOccupant.macAddress = "02:aa:bb:cc:dd:ee";
        newOccupant.reachable = true;
        QVERIFY(reused.observe(newOccupant, QDateTime::currentDateTimeUtc(), error));
        DeviceObservation movedDevice = firstCurrent;
        QVERIFY(reused.observe(movedDevice, QDateTime::currentDateTimeUtc(), error));
        QVERIFY(reused.movedAddresses({previous}, complete).isEmpty());
        QVERIFY(reused.missed({previous}, complete).isEmpty());
        QCOMPARE(reused.observations().size(), 2);
        QCOMPARE(reused.find(previous.address)->macAddress, newOccupant.macAddress);
        QVERIFY(reused.find(previous.address)->hostname.isEmpty());
        QCOMPARE(reused.find(movedDevice.address)->hostname, previous.hostname);
    }

    void inheritedMacAloneCannotRetireAnotherPreviousAddress()
    {
        Device oldAddress;
        oldAddress.address = QHostAddress("192.168.1.33");
        oldAddress.macAddress = "02:11:22:33:44:88";
        Device retainedAddress = oldAddress;
        retainedAddress.address = QHostAddress("192.168.1.34");

        LiveScanCycle cycle;
        cycle.setPreviousInventory({oldAddress, retainedAddress});
        DeviceObservation icmp;
        icmp.address = retainedAddress.address;
        icmp.method = DiscoveryMethod::Icmp;
        icmp.reachable = true;
        QString error;
        QVERIFY(cycle.observe(icmp, QDateTime::currentDateTimeUtc(), error));
        QCOMPARE(cycle.find(retainedAddress.address)->macAddress, oldAddress.macAddress);

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        QVERIFY(cycle.movedAddresses({oldAddress, retainedAddress}, complete).isEmpty());
        const auto missed = cycle.missed({oldAddress, retainedAddress}, complete);
        QCOMPARE(missed.size(), 1);
        QCOMPARE(missed.constFirst().address, oldAddress.address);
        QVERIFY(missed.constFirst().notObservedInLatestScan);
    }

    void staleNeighborCacheDoesNotRefreshLivenessOrSuppressMissed()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.50");
        previous.hostname = "cached-host";
        previous.macAddress = "02:11:22:33:44:99";
        previous.reachability = DeviceReachability::Reachable;
        previous.latencyMs = 2.5;
        previous.lastObservedUtc = QDateTime::currentDateTimeUtc().addSecs(-600);
        previous.hostnameObservedUtc = previous.lastObservedUtc;
        previous.macAddressObservedUtc = previous.lastObservedUtc;
        previous.hostnameSource = DiscoveryMethod::ReverseDns;
        previous.macAddressSource = DiscoveryMethod::Arp;

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});
        const auto cacheRead = QDateTime::currentDateTimeUtc();
        DeviceObservation cached;
        cached.address = previous.address;
        cached.method = DiscoveryMethod::Arp;
        cached.macAddress = previous.macAddress;
        cached.neighborCacheReadUtc = cacheRead;
        cached.observedUtc = cacheRead;
        cached.neighborState = NeighborCacheState::Stale;
        QString error;
        QVERIFY(cycle.observe(cached, cacheRead, error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->macAddress, previous.macAddress);
        QCOMPARE(current->hostname, previous.hostname);
        QCOMPARE(current->lastObservedUtc, previous.lastObservedUtc);
        QCOMPARE(current->macAddressObservedUtc, previous.macAddressObservedUtc);
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        QCOMPARE(current->latencyMs.value(), 2.5);
        QVERIFY(!current->notObservedInLatestScan);
        QCOMPARE(current->neighborCacheReadUtc, cacheRead);
        QVERIFY(current->neighborState.has_value());
        QCOMPARE(*current->neighborState, NeighborCacheState::Stale);

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        ScanReport incomplete = complete;
        incomplete.completedTargets = 253;
        QVERIFY(cycle.missed({previous}, incomplete).isEmpty());
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        const auto missed = cycle.missed({previous}, complete);
        QCOMPARE(missed.size(), 1);
        QCOMPARE(missed.constFirst().address, previous.address);
        QCOMPARE(missed.constFirst().lastObservedUtc, previous.lastObservedUtc);
        QCOMPARE(missed.constFirst().reachability, DeviceReachability::Unknown);
        QVERIFY(!missed.constFirst().latencyMs);
        QVERIFY(missed.constFirst().notObservedInLatestScan);
        QCOMPARE(missed.constFirst().neighborCacheReadUtc, cacheRead);
        QVERIFY(cycle.movedAddresses({previous}, complete).isEmpty());
    }

    void reachableNeighborCacheStateIsPositiveEvidence()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.54");
        previous.macAddress = "02:11:22:33:44:cc";
        previous.lastObservedUtc = QDateTime::currentDateTimeUtc().addSecs(-120);

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});
        const auto cacheRead = QDateTime::currentDateTimeUtc();
        DeviceObservation cached;
        cached.address = previous.address;
        cached.method = DiscoveryMethod::Arp;
        cached.macAddress = previous.macAddress;
        cached.reachable = true;
        cached.neighborCacheReadUtc = cacheRead;
        cached.observedUtc = cacheRead;
        cached.neighborState = NeighborCacheState::Reachable;
        QString error;
        QVERIFY(cycle.observe(cached, cacheRead, error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        QCOMPARE(current->lastObservedUtc, cacheRead);
        QVERIFY(!current->notObservedInLatestScan);
        QCOMPARE(current->neighborCacheReadUtc, cacheRead);
        QVERIFY(current->neighborState.has_value());
        QCOMPARE(*current->neighborState, NeighborCacheState::Reachable);

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        QVERIFY(cycle.missed({previous}, complete).isEmpty());
    }

    void staleNeighborMacConflictDoesNotReplaceKnownIdentity()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.51");
        previous.hostname = "known-host";
        previous.macAddress = "02:11:22:33:44:aa";
        previous.vendor = "Known Vendor";

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous});
        DeviceObservation stale;
        stale.address = previous.address;
        stale.method = DiscoveryMethod::Arp;
        stale.macAddress = "02:aa:bb:cc:dd:ee";
        stale.vendor = "Wrong Vendor";
        stale.neighborCacheReadUtc = QDateTime::currentDateTimeUtc();
        stale.neighborState = NeighborCacheState::Stale;
        QString error;
        QVERIFY(cycle.observe(stale, stale.neighborCacheReadUtc, error));

        const Device *current = cycle.find(previous.address);
        QVERIFY(current);
        QCOMPARE(current->macAddress, previous.macAddress);
        QCOMPARE(current->hostname, previous.hostname);
        QCOMPARE(current->vendor, previous.vendor);
        QCOMPARE(current->macAddressObservedUtc, previous.macAddressObservedUtc);
        QVERIFY(current->neighborState.has_value());
        QCOMPARE(*current->neighborState, NeighborCacheState::Stale);
        QVERIFY(!current->notObservedInLatestScan);
    }

    void staleNeighborCacheCannotTriggerIpMove()
    {
        Device previous;
        previous.address = QHostAddress("192.168.1.52");
        previous.macAddress = "02:11:22:33:44:bb";
        Device sameMacAtAnotherOldIp = previous;
        sameMacAtAnotherOldIp.address = QHostAddress("192.168.1.53");

        LiveScanCycle cycle;
        cycle.setPreviousInventory({previous, sameMacAtAnotherOldIp});
        DeviceObservation stale;
        stale.address = sameMacAtAnotherOldIp.address;
        stale.method = DiscoveryMethod::Arp;
        stale.macAddress = previous.macAddress;
        stale.neighborCacheReadUtc = QDateTime::currentDateTimeUtc();
        stale.neighborState = NeighborCacheState::Stale;
        QString error;
        QVERIFY(cycle.observe(stale, stale.neighborCacheReadUtc, error));

        ScanReport complete;
        complete.totalTargets = 254;
        complete.completedTargets = 254;
        QVERIFY(cycle.movedAddresses({previous, sameMacAtAnotherOldIp}, complete).isEmpty());
        const auto missed = cycle.missed({previous, sameMacAtAnotherOldIp}, complete);
        QCOMPARE(missed.size(), 2);
        QVERIFY(std::any_of(missed.cbegin(), missed.cend(),
                            [&previous](const Device &device) {
            return device.address == previous.address;
        }));
        QVERIFY(std::any_of(missed.cbegin(), missed.cend(),
                            [&sameMacAtAnotherOldIp](const Device &device) {
            return device.address == sameMacAtAnotherOldIp.address;
        }));
    }

    void reverseDnsEnrichmentDoesNotRefreshRoundLiveness()
    {
        LiveScanCycle cycle;
        DeviceObservation icmp;
        icmp.address = QHostAddress("192.168.1.24");
        icmp.method = DiscoveryMethod::Icmp;
        icmp.reachable = true;
        icmp.latencyMs = 3.0;

        const auto observed = QDateTime::currentDateTimeUtc();
        QString error;
        QVERIFY(cycle.observe(icmp, observed, error));

        DeviceObservation dns;
        dns.address = icmp.address;
        dns.method = DiscoveryMethod::ReverseDns;
        dns.hostname = "delayed-host.local";
        const auto enrichedAt = observed.addSecs(45);
        QVERIFY(cycle.observe(dns, enrichedAt, error));

        const Device *current = cycle.find(icmp.address);
        QVERIFY(current);
        QCOMPARE(current->hostname, dns.hostname);
        QCOMPARE(current->hostnameObservedUtc, enrichedAt);
        QVERIFY(current->hostnameSource.has_value());
        QCOMPARE(*current->hostnameSource, DiscoveryMethod::ReverseDns);
        QCOMPARE(current->lastObservedUtc, observed);
        QCOMPARE(current->reachability, DeviceReachability::Reachable);
        QCOMPARE(current->latencyMs.value(), 3.0);
    }

    void incompleteProviderCoveragePreservesOnlyRelevantDevices()
    {
        Device ssdpOnly;
        ssdpOnly.address=QHostAddress("192.0.2.40");
        ssdpOnly.discoveryMethods={DiscoveryMethod::Ssdp};
        ssdpOnly.providerLastObservedUtc.insert(
            DiscoveryProvider::Ssdp,QDateTime::currentDateTimeUtc().addSecs(-60));

        Device icmpOnly;
        icmpOnly.address=QHostAddress("192.0.2.41");
        icmpOnly.discoveryMethods={DiscoveryMethod::Icmp};
        icmpOnly.providerLastObservedUtc.insert(
            DiscoveryProvider::Icmp,QDateTime::currentDateTimeUtc().addSecs(-60));

        LiveScanCycle cycle;
        cycle.setPreviousInventory({ssdpOnly,icmpOnly});
        ScanReport report;
        report.totalTargets=254;
        report.completedTargets=254;
        DiscoveryProviderStatus icmpStatus;
        icmpStatus.state=DiscoveryProviderState::Completed;
        report.providerStatuses.insert(DiscoveryProvider::Icmp,icmpStatus);
        DiscoveryProviderStatus ssdpStatus;
        ssdpStatus.state=DiscoveryProviderState::Failed;
        ssdpStatus.error=QStringLiteral("injected socket failure");
        report.providerStatuses.insert(DiscoveryProvider::Ssdp,ssdpStatus);

        const auto missed=cycle.missed({ssdpOnly,icmpOnly},report);
        QCOMPARE(missed.size(),1);
        QCOMPARE(missed.constFirst().address,icmpOnly.address);
    }

    void incompleteArpCoveragePreservesArpOnlyDevice()
    {
        Device arpOnly;
        arpOnly.address=QHostAddress("192.0.2.42");
        arpOnly.discoveryMethods={DiscoveryMethod::Arp};
        arpOnly.providerLastObservedUtc.insert(
            DiscoveryProvider::ActiveArp,QDateTime::currentDateTimeUtc().addSecs(-60));

        LiveScanCycle cycle;
        cycle.setPreviousInventory({arpOnly});
        ScanReport report;
        report.totalTargets=254;
        report.completedTargets=254;
        DiscoveryProviderStatus icmpStatus;
        icmpStatus.state=DiscoveryProviderState::Completed;
        report.providerStatuses.insert(DiscoveryProvider::Icmp,icmpStatus);
        DiscoveryProviderStatus arpStatus;
        arpStatus.state=DiscoveryProviderState::Degraded;
        arpStatus.error=QStringLiteral("injected ARP failure");
        report.providerStatuses.insert(DiscoveryProvider::ActiveArp,arpStatus);
        QVERIFY(cycle.missed({arpOnly},report).isEmpty());
    }

    void newCycleDoesNotInheritStaleReachability() {
        LiveScanCycle cycle;
        DeviceObservation obs;obs.address=QHostAddress("192.168.1.2");obs.method=DiscoveryMethod::ReverseDns;
        obs.hostname="example.local";
        QString error;const auto now=QDateTime::currentDateTimeUtc();
        QVERIFY(!cycle.observe(obs,now,error));
        obs.method=DiscoveryMethod::Arp;
        obs.neighborCacheReadUtc = now;
        obs.observedUtc = now;
        obs.neighborState = NeighborCacheState::Unknown;
        QVERIFY(cycle.observe(obs,now,error));
        QVERIFY(cycle.find(obs.address)->reachability==DeviceReachability::Unknown);
        QVERIFY(!cycle.find(obs.address)->latencyMs);
        QVERIFY(cycle.find(obs.address)->notObservedInLatestScan);
        obs.method=DiscoveryMethod::ReverseDns;
        QVERIFY(cycle.observe(obs,now.addSecs(1),error));
        QVERIFY(!cycle.find(obs.address)->lastObservedUtc.isValid());
        QCOMPARE(cycle.find(obs.address)->neighborCacheReadUtc, now);
        QVERIFY(cycle.find(obs.address)->neighborState.has_value());
        QCOMPARE(*cycle.find(obs.address)->neighborState, NeighborCacheState::Unknown);
    }
};
QTEST_APPLESS_MAIN(LiveScanTests)
#include "test_live_scan_cycle.moc"
