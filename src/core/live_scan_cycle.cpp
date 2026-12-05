#include "live_scan_cycle.h"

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

bool LiveScanCycle::observe(const DeviceObservation &observation,const QDateTime &now,QString &error)
{
    // DNS enrichment alone never creates a fresh device or refreshes liveness.
    if (observation.method==DiscoveryMethod::ReverseDns && !m_current.find(observation.address))
        return false;
    if (!m_current.merge(observation,error)) return false;
    auto device=*m_current.find(observation.address);
    const auto previous = m_previousIdentity.constFind(observation.address.toIPv4Address());
    if (previous != m_previousIdentity.cend()) {
        if (device.hostname.isEmpty()) device.hostname = previous->hostname;
        if (device.macAddress.isEmpty()) device.macAddress = previous->macAddress;
        if (device.vendor.isEmpty()) device.vendor = previous->vendor;
        for (const auto method : previous->discoveryMethods) {
            if (!device.discoveryMethods.contains(method))
                device.discoveryMethods.append(method);
        }
    }
    if (observation.method!=DiscoveryMethod::ReverseDns) device.lastObservedUtc=now;
    device.notObservedInLatestScan=false;
    m_current.replace(device);
    return true;
}

QVector<Device> LiveScanCycle::missed(const QVector<Device> &previous,const ScanReport &report) const
{
    QVector<Device> result;
    if (report.cancelled || !report.error.isEmpty() || report.totalTargets==0
        || report.completedTargets!=report.totalTargets) return result;
    for (auto device:previous) {
        if (m_current.find(device.address)) continue;
        device.reachability=DeviceReachability::Unknown;
        device.latencyMs.reset();
        device.notObservedInLatestScan=true;
        result.append(device);
    }
    return result;
}
