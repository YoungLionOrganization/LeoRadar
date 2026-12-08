#include "scanner.h"
#include "icmp_probe.h"
#include "active_arp_probe.h"
#include "neighbor_table.h"
#include "device.h"
#include "network_interface_discovery.h"

#include <QtTest>
#include <QTemporaryDir>
#include <QThread>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QFile>
#include <QElapsedTimer>

#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>

#ifdef Q_OS_LINUX
namespace {
QString createExecutable(QTemporaryDir &directory, const QString &name, const QByteArray &script)
{
    const QString path = directory.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    if (file.write(script) != script.size())
        return {};
    file.close();

    const auto permissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner
        | QFileDevice::ExeOwner;
    return file.setPermissions(permissions) ? path : QString();
}
}
#endif

class ScannerTests final : public QObject
{
    Q_OBJECT

private slots:
    void activeArpProbeValidatesScopeAndCancellation()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.interfaceIndex = 999999;

        const auto invalidIpv6 = ActiveArpProbe::run(
            request, "2001:db8::1", 1000, [] { return false; });
        QCOMPARE(invalidIpv6.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(invalidIpv6.error.contains("IPv4"));

        const auto outsideSubnet = ActiveArpProbe::run(
            request, "198.51.100.10", 1000, [] { return false; });
        QCOMPARE(outsideSubnet.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(outsideSubnet.error.contains("tarama ağının"));

        const auto networkAddress = ActiveArpProbe::run(
            request, "192.0.2.0", 1000, [] { return false; });
        QCOMPARE(networkAddress.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(!networkAddress.error.isEmpty());

        const auto broadcastAddress = ActiveArpProbe::run(
            request, "192.0.2.255", 1000, [] { return false; });
        QCOMPARE(broadcastAddress.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(!broadcastAddress.error.isEmpty());

        const auto invalidTimeout = ActiveArpProbe::run(
            request, "192.0.2.10", NetworkScanner::MinimumTimeoutMs - 1,
            [] { return false; });
        QCOMPARE(invalidTimeout.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(invalidTimeout.error.contains("zaman aşımı"));

        const auto excessiveTimeout = ActiveArpProbe::run(
            request, "192.0.2.10", NetworkScanner::MaximumTimeoutMs + 1,
            [] { return false; });
        QCOMPARE(excessiveTimeout.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(excessiveTimeout.error.contains("zaman aşımı"));

        request.interfaceIndex = 0;
        const auto missingInterface = ActiveArpProbe::run(
            request, "192.0.2.10", 1000, [] { return false; });
        QCOMPARE(missingInterface.outcome, ArpProbeResult::Outcome::Failed);
        QVERIFY(missingInterface.error.contains("arayüzü"));

        const auto cancelled = ActiveArpProbe::run(
            {}, "not-an-ip", 1, [] { return true; });
        QCOMPARE(cancelled.outcome, ArpProbeResult::Outcome::Cancelled);
        QVERIFY(cancelled.error.isEmpty());
    }

    void icmpProbeValidatesInputsAndHonorsPreStartCancellation()
    {
        const QString missingExecutable = "/definitely/not/a/real/ping/executable";

        const auto invalidAddress = IcmpProbe::run(
            missingExecutable, "2001:db8::1", 1000, [] { return false; });
        QCOMPARE(invalidAddress.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(invalidAddress.error.contains("IPv4"));

        const auto multicastAddress = IcmpProbe::run(
            missingExecutable, "224.0.0.1", 1000, [] { return false; });
        QCOMPARE(multicastAddress.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(!multicastAddress.error.isEmpty());

        const auto invalidTimeout = IcmpProbe::run(
            missingExecutable, "192.0.2.1",
            NetworkScanner::MinimumTimeoutMs - 1, [] { return false; });
        QCOMPARE(invalidTimeout.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(invalidTimeout.error.contains("zaman aşımı"));

#if !defined(Q_OS_WIN)
        const auto emptyExecutable = IcmpProbe::run(
            {}, "192.0.2.1", 1000, [] { return false; });
        QCOMPARE(emptyExecutable.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(!emptyExecutable.error.isEmpty());
#endif

        const auto cancelled = IcmpProbe::run(
            missingExecutable, "192.0.2.1", 1000, [] { return true; });
        QCOMPARE(cancelled.outcome, NetworkScanner::ProbeOutcome::Cancelled);
        QVERIFY(cancelled.error.isEmpty());

        const auto failedCancellationCheck = IcmpProbe::run(
            missingExecutable, "192.0.2.1", 1000,
            []() -> bool { throw std::runtime_error("cancel check failed"); });
        QCOMPARE(failedCancellationCheck.outcome, NetworkScanner::ProbeOutcome::Cancelled);
    }

    void resolvesLoopbackRouteWithoutSendingDatagrams()
    {
        const auto interfaceIndex =
            NetworkInterfaceDiscovery::routeInterfaceIndex(QHostAddress::LocalHost);
        QVERIFY(interfaceIndex.has_value());
        QVERIFY(*interfaceIndex > 0);
    }

    void rejectsInvalidRouteLookupTargets()
    {
        QVERIFY(!NetworkInterfaceDiscovery::routeInterfaceIndex(QHostAddress()).has_value());
        QVERIFY(!NetworkInterfaceDiscovery::routeInterfaceIndex(
            QHostAddress("224.0.0.1")).has_value());
    }

    void routeBindingIdentityIncludesInterfaceAndSourceAddress()
    {
        IcmpInterfaceBinding initial;
        initial.interfaceIndex = 7;
        initial.interfaceName = "wlan0";
        initial.sourceAddress = QHostAddress("192.0.2.10");

        IcmpInterfaceBinding same = initial;
        QVERIFY(NetworkInterfaceDiscovery::sameRouteBinding(initial, same));

        IcmpInterfaceBinding changedInterface = initial;
        changedInterface.interfaceIndex = 8;
        changedInterface.interfaceName = "tun0";
        QVERIFY(!NetworkInterfaceDiscovery::sameRouteBinding(initial, changedInterface));

        IcmpInterfaceBinding changedSource = initial;
        changedSource.sourceAddress = QHostAddress("198.51.100.10");
        QVERIFY(!NetworkInterfaceDiscovery::sameRouteBinding(initial, changedSource));

        IcmpInterfaceBinding renamedInterface = initial;
        renamedInterface.interfaceName = "wlan1";
        QVERIFY(!NetworkInterfaceDiscovery::sameRouteBinding(initial, renamedInterface));

        IcmpInterfaceBinding unresolved;
        QVERIFY(!NetworkInterfaceDiscovery::sameRouteBinding(initial, unresolved));
    }

    void scanFailsClosedWhenPinnedLiveRouteIsUnavailable()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.enforceIcmpBinding = true;
        request.icmpInterfaceIndex = 999999;
        request.icmpInterfaceName = "missing0";
        request.icmpSourceAddress = QHostAddress("192.0.2.10");

        const ScanReport report = NetworkScanner::scan(request, [] { return false; });
        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.contains(QStringLiteral("sabitlenen")));
        QCOMPARE(report.completedTargets, quint32(0));
        QVERIFY(!report.cancelled);
    }

    void icmpBindingRejectsUnavailableInterfaceWithoutFallback()
    {
        IcmpInterfaceBinding binding;
        QString error;
        QVERIFY(!NetworkInterfaceDiscovery::resolveIcmpBinding(
            999999, QHostAddress("192.0.2.0"), 24, binding, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(binding.interfaceName.isEmpty());
        QVERIFY(binding.sourceAddress.isNull());
    }

    void icmpBindingSelectsRequestedInterfaceWhenSubnetsOverlap()
    {
        // Both adapters own addresses in the same CIDR. The first represents
        // the default-route adapter; the selected adapter must still win.
        QVector<IcmpInterfaceCandidate> interfaces;
        IcmpInterfaceCandidate defaultAdapter;
        defaultAdapter.interfaceIndex = 10;
        defaultAdapter.interfaceName = "eth0";
        defaultAdapter.isUp = true;
        defaultAdapter.isRunning = true;
        defaultAdapter.ipv4Addresses = {QHostAddress("192.0.2.10")};
        interfaces.append(defaultAdapter);

        IcmpInterfaceCandidate selectedAdapter;
        selectedAdapter.interfaceIndex = 11;
        selectedAdapter.interfaceName = "eth1";
        selectedAdapter.isUp = true;
        selectedAdapter.isRunning = true;
        selectedAdapter.ipv4Addresses = {QHostAddress("192.0.2.20")};
        interfaces.append(selectedAdapter);

        IcmpInterfaceBinding binding;
        QString error;
        QVERIFY2(NetworkInterfaceDiscovery::resolveIcmpBinding(
                     interfaces, 11, QHostAddress("192.0.2.0"), 24,
                     binding, error),
                 qPrintable(error));
        QCOMPARE(binding.interfaceName, QString("eth1"));
        QCOMPARE(binding.sourceAddress, QHostAddress("192.0.2.20"));
    }

    void icmpBindingUsesTheExplicitlySelectedInterface()
    {
        const auto interfaces = NetworkInterfaceDiscovery::activeIpv4Interfaces();
        if (interfaces.isEmpty())
            QSKIP("No active non-loopback IPv4 interface is available in this test environment.");

        const NetworkInterfaceInfo selected = interfaces.constFirst();
        const quint32 networkValue = selected.address.toIPv4Address() & 0xFFFFFF00u;
        const QHostAddress network(networkValue);
        IcmpInterfaceBinding binding;
        QString error;
        QVERIFY2(NetworkInterfaceDiscovery::resolveIcmpBinding(
                     selected.interfaceIndex, network, 24, binding, error),
                 qPrintable(error));
        QCOMPARE(binding.interfaceName, selected.name);
        QCOMPARE(binding.sourceAddress, selected.address);
    }

    void scanDoesNotFallBackWhenSelectedInterfaceIsUnavailable()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;
        request.interfaceIndex = 999999;

        const ScanReport report = NetworkScanner::scan(request, [] { return false; });
        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.contains("kullanılabilir değil"));
        QCOMPARE(report.completedTargets, quint32(0));
        QVERIFY(!report.cancelled);
    }

    void validatesWorkerLimit()
    {
        ScanRequest request;
        request.network = QHostAddress("192.168.1.0");
        QString error;
        request.concurrency = 0;
        QVERIFY(!NetworkScanner::validateRequest(request, error));
        request.concurrency = NetworkScanner::MaximumConcurrency + 1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));
        request.concurrency = 1;
        QVERIFY(NetworkScanner::validateRequest(request, error));
    }

    void parsesAndNormalizesIpv4Cidr()
    {
        ScanRequest request;
        QString error = "stale error";

        QVERIFY2(NetworkScanner::parseCidr("192.168.1.37/24", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("192.168.1.0"));
        QCOMPARE(request.prefixLength, 24);
        QVERIFY(error.isEmpty());
    }

    void acceptsLargestSupportedNetwork()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("10.0.0.1/20", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("10.0.0.0"));
        QCOMPARE(request.prefixLength, 20);
    }

    void acceptsSmallestSupportedNetwork()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("192.168.1.2/30", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("192.168.1.0"));
        QCOMPARE(request.prefixLength, 30);
    }

    void rejectsMalformedCidr()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1", request, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/24/extra", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/", request, error));
        QVERIFY(!NetworkScanner::parseCidr("/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/not-a-prefix", request, error));
    }

    void rejectsIpv6()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("2001:db8::1/64", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsUnsupportedPrefixes()
    {
        ScanRequest request;
        QString error;

        for (const QString cidr : {
                 "192.168.1.1/0", "192.168.1.1/19", "192.168.1.1/31",
                 "192.168.1.1/32", "192.168.1.1/33", "192.168.1.1/-1"
             }) {
            QVERIFY2(!NetworkScanner::parseCidr(cidr, request, error),
                     qPrintable(cidr));
            QVERIFY(!error.isEmpty());
        }
    }

    void rejectsInvalidIpv4Address()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("999.168.1.1/24", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsNonUnicastTargets()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("0.0.0.0/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("127.0.0.1/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("224.0.0.1/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("255.255.255.255/24", request, error));
    }

    void parsingFailureDoesNotMutateRequest()
    {
        ScanRequest request;
        request.network = QHostAddress("10.20.30.0");
        request.prefixLength = 24;
        request.timeoutMs = 2500;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("invalid/24", request, error));
        QCOMPARE(request.network.toString(), QString("10.20.30.0"));
        QCOMPARE(request.prefixLength, 24);
        QCOMPARE(request.timeoutMs, 2500);
    }

    void validatesScanRequestBoundaries()
    {
        ScanRequest request;
        request.network = QHostAddress("192.168.1.0");
        QString error;

        request.prefixLength = 20;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs;
        QVERIFY2(NetworkScanner::validateRequest(request, error), qPrintable(error));

        request.prefixLength = 30;
        request.timeoutMs = NetworkScanner::MaximumTimeoutMs;
        QVERIFY2(NetworkScanner::validateRequest(request, error), qPrintable(error));

        request.prefixLength = 19;
        QVERIFY(!NetworkScanner::validateRequest(request, error));
        QVERIFY(!error.isEmpty());

        request.prefixLength = 31;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.prefixLength = 24;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs - 1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.timeoutMs = NetworkScanner::MaximumTimeoutMs + 1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.timeoutMs = 1000;
        request.interfaceIndex = -1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));
        request.interfaceIndex = 0;

        request.network = QHostAddress("2001:db8::1");
        QVERIFY(!NetworkScanner::validateRequest(request, error));
    }

    void rejectsReservedScanNetworks()
    {
        ScanRequest request;
        QString error;
        request.prefixLength = 24;

        for (const QHostAddress &address : {
                 QHostAddress(QHostAddress::AnyIPv4),
                 QHostAddress("127.0.0.0"),
                 QHostAddress("224.0.0.0"),
                 QHostAddress(QHostAddress::Broadcast)
             }) {
            request.network = address;
            QVERIFY2(!NetworkScanner::validateRequest(request, error),
                     qPrintable(address.toString()));
            QVERIFY(!error.isEmpty());
        }
    }

    void reportsMissingPingDependency()
    {
        QTemporaryDir emptySearchPath;
        QVERIFY(emptySearchPath.isValid());

        QString error;
#if defined(Q_OS_WIN)
        QVERIFY(NetworkScanner::validateEnvironment(error, {emptySearchPath.path()}));
        QVERIFY(error.isEmpty());
#else
        QVERIFY(!NetworkScanner::validateEnvironment(error, {emptySearchPath.path()}));
        QVERIFY(!error.isEmpty());
#endif
    }

#if defined(Q_OS_WIN)
    void windowsNativeIcmpDoesNotRequirePingExecutable()
    {
        const auto result = IcmpProbe::run(
            {}, "192.0.2.1", 100, [] { return false; });
        QVERIFY(result.outcome == NetworkScanner::ProbeOutcome::NoResponse
                || result.outcome == NetworkScanner::ProbeOutcome::Reachable);
        if (result.outcome == NetworkScanner::ProbeOutcome::NoResponse)
            QVERIFY(result.error.isEmpty());
    }
#endif

    void scanRejectsInvalidRequestsWithoutProbing()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 31;

        const ScanReport report = NetworkScanner::scan(request, [] { return false; });
        QVERIFY(report.results.isEmpty());
        QVERIFY(!report.error.isEmpty());
        QVERIFY(!report.cancelled);
    }

    void scanHonorsCancellationBeforeScheduling()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        bool callbackInvoked = false;
        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return true; },
            [&callbackInvoked](const ScanResult &) { callbackInvoked = true; });

        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.isEmpty());
        QVERIFY(report.cancelled);
        QVERIFY(!callbackInvoked);
    }

    void deviceRegistryMergesPartialObservations()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation icmp;
        icmp.address = QHostAddress("192.0.2.10");
        icmp.method = DiscoveryMethod::Icmp;
        icmp.hostname = "router.local";
        icmp.vendor = "Example Networks";
        icmp.latencyMs = 7.5;
        icmp.reachable = true;
        QVERIFY2(registry.merge(icmp, error), qPrintable(error));

        DeviceObservation arp;
        arp.address = icmp.address;
        arp.method = DiscoveryMethod::Arp;
        arp.macAddress = "AA-BB-CC-DD-EE-FF";
        QVERIFY2(registry.merge(arp, error), qPrintable(error));

        DeviceObservation dns;
        dns.address = icmp.address;
        dns.method = DiscoveryMethod::ReverseDns;
        dns.hostname = "gateway.example";
        QVERIFY2(registry.merge(dns, error), qPrintable(error));

        const Device *device = registry.find(icmp.address);
        QVERIFY(device);
        QCOMPARE(registry.size(), qsizetype(1));
        QCOMPARE(device->address.toString(), QString("192.0.2.10"));
        QCOMPARE(device->hostname, QString("gateway.example"));
        QCOMPARE(device->macAddress, QString("aa:bb:cc:dd:ee:ff"));
        QCOMPARE(device->vendor, QString("Example Networks"));
        QVERIFY(device->latencyMs.has_value());
        QCOMPARE(*device->latencyMs, 7.5);
        QVERIFY(device->reachability == DeviceReachability::Reachable);
        QCOMPARE(device->discoveryMethods.size(), 3);

        QVERIFY2(registry.merge(arp, error), qPrintable(error));
        QCOMPARE(registry.find(icmp.address)->discoveryMethods.size(), 3);
    }

    void deviceRegistryNeverDowngradesReachabilityOrErasesFields()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation reachable;
        reachable.address = QHostAddress("198.51.100.20");
        reachable.method = DiscoveryMethod::Icmp;
        reachable.hostname = "host.example";
        reachable.macAddress = "02:23:45:67:89:ab";
        reachable.reachable = true;
        QVERIFY(registry.merge(reachable, error));

        DeviceObservation partial;
        partial.address = reachable.address;
        partial.method = DiscoveryMethod::Arp;
        QVERIFY(registry.merge(partial, error));

        const Device *device = registry.find(reachable.address);
        QVERIFY(device);
        QCOMPARE(device->hostname, QString("host.example"));
        QCOMPARE(device->macAddress, QString("02:23:45:67:89:ab"));
        QVERIFY(device->reachability == DeviceReachability::Reachable);
        QCOMPARE(device->discoveryMethods.size(), 2);
    }

    void deviceRegistryRejectsInvalidObservationsAtomically()
    {
        DeviceRegistry registry;
        QString error;

        DeviceObservation invalidMac;
        invalidMac.address = QHostAddress("192.0.2.1");
        invalidMac.macAddress = "not-a-mac";
        QVERIFY(!registry.merge(invalidMac, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(registry.isEmpty());

        for (const QString &mac : {
                 QString("01:23:45:67:89:ab"),
                 QString("ff:ff:ff:ff:ff:ff"),
                 QString("00:00:00:00:00:00")
             }) {
            invalidMac.macAddress = mac;
            QVERIFY2(!registry.merge(invalidMac, error), qPrintable(mac));
            QVERIFY(!error.isEmpty());
            QVERIFY(registry.isEmpty());
        }

        DeviceObservation invalidAddress;
        invalidAddress.address = QHostAddress(QHostAddress::AnyIPv4);
        QVERIFY(!registry.merge(invalidAddress, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(registry.isEmpty());

        DeviceObservation invalidLatency;
        invalidLatency.address = QHostAddress("192.0.2.2");
        invalidLatency.latencyMs = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!registry.merge(invalidLatency, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(registry.isEmpty());
    }

    void deviceRegistrySnapshotUsesNumericIpv4Order()
    {
        DeviceRegistry registry;
        QString error;

        for (const QString &ip : {QString("192.0.2.10"), QString("192.0.2.2"),
                                  QString("192.0.2.1")}) {
            DeviceObservation observation;
            observation.address = QHostAddress(ip);
            QVERIFY2(registry.merge(observation, error), qPrintable(error));
        }

        const QVector<Device> devices = registry.snapshot();
        QCOMPARE(devices.size(), 3);
        QCOMPARE(devices.at(0).address.toString(), QString("192.0.2.1"));
        QCOMPARE(devices.at(1).address.toString(), QString("192.0.2.2"));
        QCOMPARE(devices.at(2).address.toString(), QString("192.0.2.10"));

        registry.clear();
        QVERIFY(registry.isEmpty());
    }

    void neighborTableRejectsInvalidRequestsWithoutReadingTheSystemTable()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.interfaceIndex = -1;

        const NeighborTableReport report = NeighborTableReader::read(request);
        QVERIFY(report.observations.isEmpty());
        QVERIFY(!report.error.isEmpty());
    }

    void neighborTableCanReadSystemCacheWithoutAssumingHostAvailability()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.interfaceIndex = 0;

        const NeighborTableReport report = NeighborTableReader::read(request);
        QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
        for (const DeviceObservation &observation : report.observations) {
            QVERIFY(observation.address.protocol() == QAbstractSocket::IPv4Protocol);
            QVERIFY(observation.method == DiscoveryMethod::Arp);
            QVERIFY(!observation.macAddress.isEmpty());
        }
    }

    void scanReportsMonotonicProgressAndTargetCounts()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 28;
        request.timeoutMs = 1000;

        QMutex progressMutex;
        QVector<quint32> progressValues;
        quint32 reportedTotal = 0;
        const auto onProgress = [&](quint32 completed, quint32 total) {
            QMutexLocker lock(&progressMutex);
            progressValues.append(completed);
            reportedTotal = total;
        };
        const NetworkScanner::ProbeFunction noResponse =
            [](const QString &, int, const NetworkScanner::CancelCheck &) {
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::NoResponse, {}};
            };

        const ScanReport report = NetworkScanner::scan(
            request, [] { return false; }, {}, noResponse, onProgress);

        QCOMPARE(report.totalTargets, quint32(14));
        QCOMPARE(report.completedTargets, report.totalTargets);
        QCOMPARE(reportedTotal, report.totalTargets);
        QVERIFY(!progressValues.isEmpty());
        QCOMPARE(progressValues.constLast(), report.totalTargets);
        for (qsizetype index = 1; index < progressValues.size(); ++index)
            QVERIFY(progressValues[index] > progressValues[index - 1]);
    }

    void scanUsesInjectedProbeAndReturnsStableResults()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 29;

        std::atomic_int probeCalls{0};
        std::atomic_int resultCallbacks{0};
        std::atomic_int observedTimeout{-1};
        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return false; },
            [&resultCallbacks](const ScanResult &) {
                resultCallbacks.fetch_add(1, std::memory_order_relaxed);
            },
            [&probeCalls, &observedTimeout](const QString &ip, int timeoutMs,
                                                const NetworkScanner::CancelCheck &) {
                probeCalls.fetch_add(1, std::memory_order_relaxed);
                observedTimeout.store(timeoutMs, std::memory_order_relaxed);
                if (ip.endsWith(".1"))
                    QThread::msleep(30);
                else if (ip.endsWith(".2"))
                    QThread::msleep(15);
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Reachable, {}};
            });

        QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
        QVERIFY(!report.cancelled);
        QCOMPARE(probeCalls.load(), 6);
        QCOMPARE(resultCallbacks.load(), 6);
        QCOMPARE(observedTimeout.load(), 1000);
        QCOMPARE(report.results.size(), 6);
        for (int index = 0; index < report.results.size(); ++index) {
            QCOMPARE(report.results.at(index).ip,
                     QString("192.0.2.%1").arg(index + 1));
        }
    }

    void scanInvokesResultCallbacksConcurrently()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 29;

        std::atomic_int activeCallbacks{0};
        std::atomic_int maximumConcurrentCallbacks{0};
        std::atomic_int callbackCount{0};
        const auto onResult = [&](const ScanResult &) {
            const int active =
                activeCallbacks.fetch_add(1, std::memory_order_relaxed) + 1;
            int observed = maximumConcurrentCallbacks.load(std::memory_order_relaxed);
            while (active > observed
                   && !maximumConcurrentCallbacks.compare_exchange_weak(
                       observed, active, std::memory_order_relaxed)) {
            }
            callbackCount.fetch_add(1, std::memory_order_relaxed);
            QThread::msleep(15);
            activeCallbacks.fetch_sub(1, std::memory_order_relaxed);
        };
        const NetworkScanner::ProbeFunction reachableProbe =
            [](const QString &, int, const NetworkScanner::CancelCheck &) {
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Reachable, {}};
            };

        const ScanReport report = NetworkScanner::scan(
            request, [] { return false; }, onResult, reachableProbe);

        QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
        QVERIFY(!report.cancelled);
        QCOMPARE(callbackCount.load(std::memory_order_relaxed), 6);
        QVERIFY(maximumConcurrentCallbacks.load(std::memory_order_relaxed) > 1);
        QCOMPARE(report.results.size(), 6);
    }

    void scanReportsInjectedProbeFailures()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return false; },
            {},
            [](const QString &, int, const NetworkScanner::CancelCheck &) {
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Failed, "controlled probe failure"};
            });

        QVERIFY(report.results.isEmpty());
        QCOMPARE(report.error, QString("controlled probe failure"));
        QVERIFY(!report.cancelled);
    }

#ifdef Q_OS_LINUX
    void icmpProbeBindsToTheRequestedInterface()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString argumentsPath = directory.filePath("arguments.txt");
        const QByteArray script = QString(
            "#!/bin/sh\nprintf '%s\n' \"$@\" > '%1'\necho '64 bytes from 192.0.2.1: time=1.00 ms'\nexit 0\n")
            .arg(argumentsPath).toUtf8();
        const QString executable = createExecutable(directory, "ping-bound", script);
        QVERIFY(!executable.isEmpty());

        const auto result = IcmpProbe::run(
            executable, "192.0.2.1", 1000, [] { return false; },
            "test-interface", QHostAddress("192.0.2.2"));
        QCOMPARE(result.outcome, NetworkScanner::ProbeOutcome::Reachable);

        QFile argumentsFile(argumentsPath);
        QVERIFY(argumentsFile.open(QIODevice::ReadOnly));
        const QStringList arguments = QString::fromUtf8(argumentsFile.readAll())
                                          .split('\n', Qt::SkipEmptyParts);
        const qsizetype interfaceOption = arguments.indexOf("-I");
        QVERIFY2(interfaceOption >= 0, qPrintable(arguments.join(QLatin1Char('|'))));
        QVERIFY(interfaceOption + 1 < arguments.size());
        QCOMPARE(arguments.at(interfaceOption + 1), QString("test-interface"));
    }

    void icmpProbeExtractsRoundTripTime()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = createExecutable(
            directory, "ping-latency",
            "#!/bin/sh\necho '64 bytes from 192.0.2.1: icmp_seq=1 ttl=64 time=12.34 ms'\nexit 0\n");
        QVERIFY(!executable.isEmpty());

        const auto result = IcmpProbe::run(
            executable, "192.0.2.1", 1000, [] { return false; });
        QCOMPARE(result.outcome, NetworkScanner::ProbeOutcome::Reachable);
        QVERIFY(result.latencyMs.has_value());
        QVERIFY(std::abs(*result.latencyMs - 12.34) < 0.001);
    }

    void icmpProbeUsesDeterministicLocaleAndParsesBounds()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = createExecutable(
            directory, "ping-bound",
            "#!/bin/sh\n[ \"$LC_ALL\" = C ] && [ \"$LANG\" = C ] || exit 99\n"
            "echo '64 bytes from 192.0.2.1: time<1 ms'\nexit 0\n");
        QVERIFY(!executable.isEmpty());
        const auto bounded = IcmpProbe::run(executable, "192.0.2.1", 1000, [] { return false; });
        QCOMPARE(bounded.outcome, NetworkScanner::ProbeOutcome::Reachable);
        QVERIFY(bounded.latencyMs.has_value());
        QCOMPARE(*bounded.latencyMs, 1.0);
        const QString comma = createExecutable(directory, "ping-comma",
            "#!/bin/sh\necho '64 bytes from 192.0.2.1: time=2,75 ms'\nexit 0\n");
        QVERIFY(!comma.isEmpty());
        const auto measured = IcmpProbe::run(comma, "192.0.2.1", 1000, [] { return false; });
        QCOMPARE(measured.outcome, NetworkScanner::ProbeOutcome::Reachable);
        QVERIFY(measured.latencyMs.has_value());
        QCOMPARE(*measured.latencyMs, 2.75);
    }

    void icmpProbeReportsStartupFailure()
    {
        const auto result = IcmpProbe::run(
            "/definitely/not/a/real/ping/executable",
            "192.0.2.1", 1000, [] { return false; });

        QVERIFY(result.outcome == NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(!result.error.isEmpty());
    }

    void icmpProbeDistinguishesNoReplyFromExecutionError()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString noReplyExecutable = createExecutable(
            directory, "no-reply", "#!/bin/sh\nexit 1\n");
        const QString errorExecutable = createExecutable(
            directory, "error", "#!/bin/sh\nexit 2\n");
        QVERIFY(!noReplyExecutable.isEmpty());
        QVERIFY(!errorExecutable.isEmpty());

        const auto noReply = IcmpProbe::run(
            noReplyExecutable, "192.0.2.1", 1000, [] { return false; });
        QVERIFY(noReply.outcome == NetworkScanner::ProbeOutcome::NoResponse);
        QVERIFY(noReply.error.isEmpty());

        const auto error = IcmpProbe::run(
            errorExecutable, "192.0.2.1", 1000, [] { return false; });
        QVERIFY(error.outcome == NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(error.error.contains("çıkış koduyla"));
    }

    void icmpProbeTerminatesTimedOutProcess()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = createExecutable(
            directory, "slow-ping", "#!/bin/sh\nexec sleep 5\n");
        QVERIFY(!executable.isEmpty());

        QElapsedTimer elapsed;
        elapsed.start();
        const auto result = IcmpProbe::run(
            executable, "192.0.2.1", 100, [] { return false; });

        QCOMPARE(result.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(result.error.contains("tamamlanmadı"));
        QVERIFY(elapsed.elapsed() < 4000);
    }

    void icmpProbeCancelsRunningProcess()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = createExecutable(
            directory, "slow-ping", "#!/bin/sh\nexec sleep 5\n");
        QVERIFY(!executable.isEmpty());

        std::atomic_bool cancel{false};
        NetworkScanner::ProbeResult result;
        std::thread probeThread([&] {
            result = IcmpProbe::run(
                executable, "192.0.2.1", 1000,
                [&cancel] { return cancel.load(std::memory_order_relaxed); });
        });

        QThread::msleep(200);
        cancel.store(true, std::memory_order_relaxed);
        probeThread.join();

        QVERIFY(result.outcome == NetworkScanner::ProbeOutcome::Cancelled);
        QVERIFY(result.error.isEmpty());
    }

    void icmpProbeReportsAbnormalProcessExit()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = createExecutable(
            directory, "crash-ping", "#!/bin/sh\nkill -SEGV $$\n");
        QVERIFY(!executable.isEmpty());

        const auto result = IcmpProbe::run(
            executable, "192.0.2.1", 1000, [] { return false; });
        QCOMPARE(result.outcome, NetworkScanner::ProbeOutcome::Failed);
        QVERIFY(result.error.contains("beklenmedik biçimde"));
    }
#endif

    void scanTreatsProbeOriginatedCancellationAsCancellation()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 28;

        std::atomic<quint32> probeCalls{0};
        const NetworkScanner::ProbeFunction cancelledProbe =
            [&probeCalls](const QString &, int,
                          const NetworkScanner::CancelCheck &) {
                probeCalls.fetch_add(1, std::memory_order_relaxed);
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Cancelled, {}};
            };

        const ScanReport report = NetworkScanner::scan(
            request, [] { return false; }, {}, cancelledProbe);

        QVERIFY(probeCalls.load(std::memory_order_relaxed) > 0);
        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.isEmpty());
        QVERIFY(report.cancelled);
        QVERIFY(report.completedTargets < report.totalTargets);
    }

    void scanCancelsDuringActiveInjectedProbe()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        std::atomic_bool cancel{false};
        std::atomic_bool probeStarted{false};
        ScanReport report;
        std::thread scanThread([&] {
            report = NetworkScanner::scan(
                request,
                [&cancel] { return cancel.load(std::memory_order_relaxed); },
                {},
                [&probeStarted](const QString &, int,
                                const NetworkScanner::CancelCheck &shouldStop) {
                    probeStarted.store(true, std::memory_order_relaxed);
                    while (!shouldStop())
                        QThread::msleep(1);
                    return NetworkScanner::ProbeResult{
                        NetworkScanner::ProbeOutcome::Cancelled, {}};
                });
        });

        for (int attempt = 0; attempt < 1000
             && !probeStarted.load(std::memory_order_relaxed); ++attempt) {
            QThread::msleep(1);
        }
        const bool started = probeStarted.load(std::memory_order_relaxed);
        cancel.store(true, std::memory_order_relaxed);
        scanThread.join();

        QVERIFY(started);
        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.isEmpty());
        QVERIFY(report.cancelled);
    }
};

QTEST_GUILESS_MAIN(ScannerTests)

#include "test_scanner.moc"
