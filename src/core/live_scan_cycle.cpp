#include "live_scan_cycle.h"

bool LiveScanCycle::observe(const DeviceObservation &observation,const QDateTime &now,QString &error)
{
    // DNS enrichment alone never creates a fresh device or refreshes liveness.
    if (observation.method==DiscoveryMethod::ReverseDns && !m_current.find(observation.address))
        return false;
    if (!m_current.merge(observation,error)) return false;
    auto device=*m_current.find(observation.address);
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
