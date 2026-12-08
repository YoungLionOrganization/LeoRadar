#include "live_scan_cycle.h"

#include <QSet>

namespace {
QString normalizedMac(const QString &value)
{
    QString result = value.trimmed().toLower();
    result.replace('-', ':');
    return result;
}

void clearInheritedField(QString &value, QDateTime &observedUtc,
                         std::optional<DiscoveryMethod> &source,
                         const QString &previousValue,
                         const QDateTime &previousObservedUtc)
{
    if (value == previousValue && observedUtc == previousObservedUtc) {
        value.clear();
        observedUtc = QDateTime();
        source.reset();
    }
}

bool hasCompleteProviderCoverage(const Device &device, const ScanReport &report)
{
    // Legacy/test reports without provider metadata retain the old ICMP-only
    // completion rule. Production ScanController always records requested providers.
    if (report.providerStatuses.isEmpty())
        return true;

    QSet<DiscoveryProvider> required;
    for (auto it = device.providerLastObservedUtc.cbegin();
         it != device.providerLastObservedUtc.cend(); ++it) {
        if (it.key() != DiscoveryProvider::ReverseDns)
            required.insert(it.key());
    }
    if (required.isEmpty()) {
        for (const DiscoveryMethod method : device.discoveryMethods) {
            const DiscoveryProvider provider = discoveryProviderFor(method);
            if (provider != DiscoveryProvider::ReverseDns)
                required.insert(provider);
        }
    }

    for (const DiscoveryProvider provider : required) {
        const auto status = report.providerStatuses.constFind(provider);
        if (status == report.providerStatuses.cend()
            || status->state != DiscoveryProviderState::Completed)
            return false;
    }
    return true;
}

QDateTime latestIdentityObservation(const Device &device)
{
    QDateTime latest;
    const QDateTime *candidates[] = {
        &device.hostnameObservedUtc,
        &device.macAddressObservedUtc,
        &device.vendorObservedUtc
    };
    for (const QDateTime *candidate : candidates) {
        if (candidate->isValid() && (!latest.isValid() || *candidate > latest))
            latest = *candidate;
    }
    return latest;
}
}

void LiveScanCycle::setPreviousInventory(const QVector<Device> &devices)
{
    m_previousIdentity.clear();
    m_currentPositiveAddresses.clear();
    m_currentMacEvidence.clear();
    for (const auto &device : devices) {
        if (device.address.protocol() == QAbstractSocket::IPv4Protocol
            && !device.address.isNull()) {
            m_previousIdentity.insert(device.address.toIPv4Address(), device);
        }
    }
}

bool LiveScanCycle::observe(const DeviceObservation &observation,
                            const QDateTime &now, QString &error)
{
    const quint32 addressKey = observation.address.toIPv4Address();

    // DNS enrichment alone never creates a fresh device or refreshes liveness.
    if (observation.method == DiscoveryMethod::ReverseDns
        && !m_current.find(observation.address)) {
        return false;
    }

    DeviceObservation timedObservation = observation;
    if (!timedObservation.observedUtc.isValid()) {
        timedObservation.observedUtc = observation.neighborCacheReadUtc.isValid()
            ? observation.neighborCacheReadUtc : now;
    }

    // A stale cache entry must not replace a previously known identity at the
    // same IP. Keep its state/read time, but discard conflicting MAC-derived data.
    const bool cacheOnlyNeighbor = observation.method == DiscoveryMethod::Arp
        && observation.neighborCacheReadUtc.isValid() && !observation.reachable;
    if (cacheOnlyNeighbor && !timedObservation.macAddress.isEmpty()) {
        QString trustedMac;
        if (const Device *current = m_current.find(observation.address))
            trustedMac = normalizedMac(current->macAddress);
        if (trustedMac.isEmpty()) {
            const auto previous = m_previousIdentity.constFind(addressKey);
            if (previous != m_previousIdentity.cend())
                trustedMac = normalizedMac(previous->macAddress);
        }
        const QString cachedMac = normalizedMac(timedObservation.macAddress);
        if (isValidUnicastMacAddress(trustedMac)
            && cachedMac != trustedMac) {
            timedObservation.macAddress.clear();
            timedObservation.vendor.clear();
        }
    }

    if (!m_current.merge(timedObservation, error))
        return false;

    const QString observedMac = normalizedMac(timedObservation.macAddress);
    const bool hasFreshMacEvidence = observation.reachable
        && isValidUnicastMacAddress(observedMac);
    if (observation.reachable) {
        m_currentPositiveAddresses.insert(addressKey);
        if (hasFreshMacEvidence)
            m_currentMacEvidence.insert(addressKey, observedMac);
    }

    Device device = *m_current.find(observation.address);
    const QString currentMac = normalizedMac(device.macAddress);
    const bool currentHasMac = isValidUnicastMacAddress(currentMac);
    const auto previous = m_previousIdentity.constFind(addressKey);
    if (previous != m_previousIdentity.cend()) {
        const QString previousMac = normalizedMac(previous->macAddress);
        const bool previousHasMac = isValidUnicastMacAddress(previousMac);

        // A missing MAC in this round is not contradictory evidence: retain the
        // prior link-layer identity, but keep its original observation time.
        const bool noNewMacEvidence = !currentHasMac && previousHasMac;
        const bool sameMacEvidence = currentHasMac && previousHasMac
            && currentMac == previousMac;

        if (noNewMacEvidence || sameMacEvidence) {
            for (auto it = previous->providerLastObservedUtc.cbegin();
                 it != previous->providerLastObservedUtc.cend(); ++it) {
                if (!device.providerLastObservedUtc.contains(it.key()))
                    device.providerLastObservedUtc.insert(it.key(), it.value());
            }
            if (device.hostname.isEmpty()) {
                device.hostname = previous->hostname;
                device.hostnameObservedUtc = previous->hostnameObservedUtc;
                device.hostnameSource = previous->hostnameSource;
            }
            if (device.macAddress.isEmpty()) {
                device.macAddress = previous->macAddress;
                device.macAddressObservedUtc = previous->macAddressObservedUtc;
                device.macAddressSource = previous->macAddressSource;
            } else if (!device.macAddressObservedUtc.isValid()
                       && previous->macAddressObservedUtc.isValid()) {
                device.macAddressObservedUtc = previous->macAddressObservedUtc;
                if (previous->macAddressSource.has_value())
                    device.macAddressSource = previous->macAddressSource;
            }
            if (device.vendor.isEmpty()) {
                device.vendor = previous->vendor;
                device.vendorObservedUtc = previous->vendorObservedUtc;
                device.vendorSource = previous->vendorSource;
            } else if (!device.vendorObservedUtc.isValid()
                       && previous->vendorObservedUtc.isValid()) {
                device.vendorObservedUtc = previous->vendorObservedUtc;
                if (previous->vendorSource.has_value())
                    device.vendorSource = previous->vendorSource;
            }
            for (const auto method : previous->discoveryMethods) {
                if (!device.discoveryMethods.contains(method))
                    device.discoveryMethods.append(method);
            }
        } else {
            // A newly observed or changed MAC cannot inherit the old IP's
            // hostname/vendor. Also remove metadata copied earlier in this
            // round if a later observation reveals the MAC conflict.
            clearInheritedField(device.hostname, device.hostnameObservedUtc,
                                device.hostnameSource, previous->hostname,
                                previous->hostnameObservedUtc);
            clearInheritedField(device.vendor, device.vendorObservedUtc,
                                device.vendorSource, previous->vendor,
                                previous->vendorObservedUtc);
        }
    }

    // A DHCP move can place the same positively observed unicast MAC at a new
    // IP. Cache-only entries never transfer identity or retire an old address.
    if (hasFreshMacEvidence) {
        const Device *matchingPrevious = nullptr;
        QDateTime matchingFreshness;
        for (auto it = m_previousIdentity.cbegin(); it != m_previousIdentity.cend(); ++it) {
            if (it->address == device.address
                || normalizedMac(it->macAddress) != observedMac) {
                continue;
            }
            const QDateTime freshness = latestIdentityObservation(it.value());
            if (!matchingPrevious
                || (freshness.isValid()
                    && (!matchingFreshness.isValid() || freshness > matchingFreshness))) {
                matchingPrevious = &it.value();
                matchingFreshness = freshness;
            }
        }

        if (matchingPrevious) {
            for (auto it = matchingPrevious->providerLastObservedUtc.cbegin();
                 it != matchingPrevious->providerLastObservedUtc.cend(); ++it) {
                if (!device.providerLastObservedUtc.contains(it.key()))
                    device.providerLastObservedUtc.insert(it.key(), it.value());
            }
            if (device.hostname.isEmpty()) {
                device.hostname = matchingPrevious->hostname;
                device.hostnameObservedUtc = matchingPrevious->hostnameObservedUtc;
                device.hostnameSource = matchingPrevious->hostnameSource;
            }
            if (device.vendor.isEmpty()) {
                device.vendor = matchingPrevious->vendor;
                device.vendorObservedUtc = matchingPrevious->vendorObservedUtc;
                device.vendorSource = matchingPrevious->vendorSource;
            }
            for (const auto method : matchingPrevious->discoveryMethods) {
                if (!device.discoveryMethods.contains(method))
                    device.discoveryMethods.append(method);
            }
        }
    }

    if (observation.reachable) {
        device.lastObservedUtc = timedObservation.observedUtc.isValid()
            ? timedObservation.observedUtc.toUTC() : now;
        device.notObservedInLatestScan = false;
    } else if (observation.method != DiscoveryMethod::ReverseDns
               && !m_currentPositiveAddresses.contains(addressKey)) {
        // Cache-only evidence must not refresh liveness. Preserve the previous
        // state until the round is complete; missed() marks it unknown only
        // after a complete, successful round.
        if (previous != m_previousIdentity.cend()) {
            device.reachability = previous->reachability;
            device.latencyMs = previous->latencyMs;
            device.lastObservedUtc = previous->lastObservedUtc;
            device.notObservedInLatestScan = previous->notObservedInLatestScan;
        } else {
            device.reachability = DeviceReachability::Unknown;
            device.latencyMs.reset();
            device.notObservedInLatestScan = true;
        }
    }

    m_current.replace(device);
    return true;
}

QVector<QHostAddress> LiveScanCycle::movedAddresses(
    const QVector<Device> &previous, const ScanReport &report) const
{
    QVector<QHostAddress> result;
    if (report.cancelled || !report.error.isEmpty() || report.totalTargets == 0
        || report.completedTargets != report.totalTargets) {
        return result;
    }

    QSet<QString> currentMacs;
    for (auto it = m_currentMacEvidence.cbegin(); it != m_currentMacEvidence.cend(); ++it)
        currentMacs.insert(it.value());

    for (const Device &device : previous) {
        // A simultaneously observed old IP remains a current address, even if
        // the same adapter is also observed on another address.
        if (m_currentPositiveAddresses.contains(device.address.toIPv4Address()))
            continue;

        if (!hasCompleteProviderCoverage(device, report))
            continue;
        const QString mac = normalizedMac(device.macAddress);
        if (isValidUnicastMacAddress(mac) && currentMacs.contains(mac))
            result.append(device.address);
    }
    return result;
}

QVector<Device> LiveScanCycle::missed(const QVector<Device> &previous,
                                      const ScanReport &report) const
{
    QVector<Device> result;
    if (report.cancelled || !report.error.isEmpty() || report.totalTargets == 0
        || report.completedTargets != report.totalTargets) {
        return result;
    }

    QSet<quint32> moved;
    for (const QHostAddress &address : movedAddresses(previous, report))
        moved.insert(address.toIPv4Address());

    for (auto device : previous) {
        if (!hasCompleteProviderCoverage(device, report))
            continue;
        const quint32 addressKey = device.address.toIPv4Address();
        if (m_currentPositiveAddresses.contains(addressKey)
            || moved.contains(addressKey)) {
            continue;
        }

        if (const Device *currentEvidence = m_current.find(device.address)) {
            const QString previousMac = normalizedMac(device.macAddress);
            const QString currentMac = normalizedMac(currentEvidence->macAddress);
            const bool macCompatible = previousMac.isEmpty()
                || currentMac.isEmpty() || previousMac == currentMac;
            if (macCompatible) {
                if (!currentEvidence->hostname.isEmpty()
                    && (device.hostname.isEmpty()
                        || (currentEvidence->hostnameObservedUtc.isValid()
                            && (!device.hostnameObservedUtc.isValid()
                                || currentEvidence->hostnameObservedUtc > device.hostnameObservedUtc)))) {
                    device.hostname = currentEvidence->hostname;
                    device.hostnameObservedUtc = currentEvidence->hostnameObservedUtc;
                    device.hostnameSource = currentEvidence->hostnameSource;
                }
                if (!currentEvidence->macAddress.isEmpty()
                    && (device.macAddress.isEmpty()
                        || (currentEvidence->macAddressObservedUtc.isValid()
                            && (!device.macAddressObservedUtc.isValid()
                                || currentEvidence->macAddressObservedUtc > device.macAddressObservedUtc)))) {
                    device.macAddress = currentEvidence->macAddress;
                    device.macAddressObservedUtc = currentEvidence->macAddressObservedUtc;
                    device.macAddressSource = currentEvidence->macAddressSource;
                }
                if (!currentEvidence->vendor.isEmpty()
                    && (device.vendor.isEmpty()
                        || (currentEvidence->vendorObservedUtc.isValid()
                            && (!device.vendorObservedUtc.isValid()
                                || currentEvidence->vendorObservedUtc > device.vendorObservedUtc)))) {
                    device.vendor = currentEvidence->vendor;
                    device.vendorObservedUtc = currentEvidence->vendorObservedUtc;
                    device.vendorSource = currentEvidence->vendorSource;
                }
                for (const auto method : currentEvidence->discoveryMethods) {
                    if (!device.discoveryMethods.contains(method))
                        device.discoveryMethods.append(method);
                }
            }
            if (currentEvidence->neighborCacheReadUtc.isValid())
                device.neighborCacheReadUtc = currentEvidence->neighborCacheReadUtc;
            if (currentEvidence->neighborState.has_value())
                device.neighborState = currentEvidence->neighborState;
        }

        device.reachability = DeviceReachability::Unknown;
        device.latencyMs.reset();
        device.notObservedInLatestScan = true;
        result.append(device);
    }
    return result;
}
