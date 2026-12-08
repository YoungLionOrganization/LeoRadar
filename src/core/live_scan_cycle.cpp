#include "live_scan_cycle.h"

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
}

void LiveScanCycle::setPreviousInventory(const QVector<Device> &devices)
{
    m_previousIdentity.clear();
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
    // DNS enrichment alone never creates a fresh device or refreshes liveness.
    if (observation.method == DiscoveryMethod::ReverseDns
        && !m_current.find(observation.address)) {
        return false;
    }

    DeviceObservation timedObservation = observation;
    if (!timedObservation.observedUtc.isValid())
        timedObservation.observedUtc = now;

    if (!m_current.merge(timedObservation, error))
        return false;

    Device device = *m_current.find(observation.address);
    const auto previous = m_previousIdentity.constFind(observation.address.toIPv4Address());
    if (previous != m_previousIdentity.cend()) {
        const QString currentMac = normalizedMac(device.macAddress);
        const QString previousMac = normalizedMac(previous->macAddress);
        const bool currentHasMac = !currentMac.isEmpty();
        const bool previousHasMac = !previousMac.isEmpty();

        // A missing MAC in this round is not contradictory evidence: retain the
        // prior link-layer identity, but keep its original observation time.
        const bool noNewMacEvidence = !currentHasMac && previousHasMac;
        const bool sameMacEvidence = currentHasMac && previousHasMac
            && currentMac == previousMac;

        if (noNewMacEvidence || sameMacEvidence) {
            if (device.hostname.isEmpty()) {
                device.hostname = previous->hostname;
                device.hostnameObservedUtc = previous->hostnameObservedUtc;
                device.hostnameSource = previous->hostnameSource;
            }
            if (device.macAddress.isEmpty()) {
                device.macAddress = previous->macAddress;
                device.macAddressObservedUtc = previous->macAddressObservedUtc;
                device.macAddressSource = previous->macAddressSource;
            }
            if (device.vendor.isEmpty()) {
                device.vendor = previous->vendor;
                device.vendorObservedUtc = previous->vendorObservedUtc;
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

    if (observation.method != DiscoveryMethod::ReverseDns)
        device.lastObservedUtc = now;
    device.notObservedInLatestScan = false;
    m_current.replace(device);
    return true;
}

QVector<Device> LiveScanCycle::missed(const QVector<Device> &previous,
                                      const ScanReport &report) const
{
    QVector<Device> result;
    if (report.cancelled || !report.error.isEmpty() || report.totalTargets == 0
        || report.completedTargets != report.totalTargets) {
        return result;
    }

    for (auto device : previous) {
        if (m_current.find(device.address))
            continue;
        device.reachability = DeviceReachability::Unknown;
        device.latencyMs.reset();
        device.notObservedInLatestScan = true;
        result.append(device);
    }
    return result;
}
