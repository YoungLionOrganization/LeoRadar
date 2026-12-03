#include "network_map.h"

#include <QAbstractSocket>
#include <QMap>
#include <algorithm>
#include <cmath>

QString NetworkMapGroup::cidr() const
{
    return QStringLiteral("%1/%2").arg(network.toString()).arg(prefixLength);
}

bool NetworkMapModel::matches(const Device &device, const QString &query, MapStatusFilter filter)
{
    if (filter == MapStatusFilter::Reachable && device.reachability != DeviceReachability::Reachable)
        return false;
    if (filter == MapStatusFilter::Unknown && device.reachability != DeviceReachability::Unknown)
        return false;
    const QString term = query.trimmed();
    return term.isEmpty() || device.address.toString().contains(term, Qt::CaseInsensitive)
        || device.hostname.contains(term, Qt::CaseInsensitive)
        || device.macAddress.contains(term, Qt::CaseInsensitive)
        || device.vendor.contains(term, Qt::CaseInsensitive);
}

QVector<NetworkMapGroup> NetworkMapModel::groups(const QVector<Device> &devices,
                                                 const QHostAddress &scope, int prefix,
                                                 const QString &query, MapStatusFilter filter)
{
    if (scope.protocol() != QAbstractSocket::IPv4Protocol || prefix < 20 || prefix > 30)
        return {};
    // /24 is a visual partition for larger scans; it does not establish a real subnet.
    const int groupingPrefix = qMax(prefix, 24);
    const quint32 mask = 0xffffffffu << (32 - groupingPrefix);
    QMap<quint32, QMap<quint32, Device>> partitions;
    for (const auto &device : devices) {
        if (device.address.protocol() != QAbstractSocket::IPv4Protocol
            || !device.address.isInSubnet(scope, prefix) || !matches(device, query, filter))
            continue;
        const quint32 ip = device.address.toIPv4Address();
        partitions[ip & mask].insert(ip, device);
    }
    QVector<NetworkMapGroup> result;
    result.reserve(partitions.size());
    for (auto it = partitions.cbegin(); it != partitions.cend(); ++it) {
        NetworkMapGroup group{QHostAddress(it.key()), groupingPrefix, {}};
        group.devices.reserve(it.value().size());
        for (const auto &device : it.value())
            group.devices.append(device);
        result.append(group);
    }
    return result;
}

MapDetectionHistory NetworkPerformanceModel::detectionHistory(const QVector<HistoryEntry> &entries,
    const QHostAddress &network, int prefix, int interfaceIndex)
{
    MapDetectionHistory result;
    if (network.protocol() != QAbstractSocket::IPv4Protocol || prefix < 20 || prefix > 30)
        return result;
    for (const auto &entry : entries) {
        if (entry.request.network != network || entry.request.prefixLength != prefix
            || entry.request.interfaceIndex != interfaceIndex || entry.report.cancelled
            || !entry.report.error.isEmpty() || entry.report.totalTargets == 0
            || entry.report.completedTargets != entry.report.totalTargets)
            continue;
        ++result.scans;
        QSet<quint32> seen;
        for (const auto &device : entry.devices)
            if (device.address.protocol() == QAbstractSocket::IPv4Protocol
                && device.address.isInSubnet(network, prefix)
                && device.reachability == DeviceReachability::Reachable)
                seen.insert(device.address.toIPv4Address());
        for (auto ip : seen) ++result.detections[ip];
    }
    return result;
}

MapPerformanceReading NetworkPerformanceModel::reading(const Device &device, MapPerformanceLayer layer,
    const MapDetectionHistory &history)
{
    if (layer == MapPerformanceLayer::Latency && device.latencyMs
        && std::isfinite(*device.latencyMs) && *device.latencyMs >= 0) {
        const double ms = *device.latencyMs;
        return {ms <= 20 ? MapHeatLevel::Good : ms <= 100 ? MapHeatLevel::Fair : MapHeatLevel::Poor, ms};
    }
    if (layer == MapPerformanceLayer::Reachability && device.reachability == DeviceReachability::Reachable)
        return {MapHeatLevel::Good, 1.0};
    if (layer == MapPerformanceLayer::DetectionRate && history.scans >= 2
        && device.address.protocol() == QAbstractSocket::IPv4Protocol) {
        const double percent = 100.0 * history.detections.value(device.address.toIPv4Address()) / history.scans;
        return {percent >= 90 ? MapHeatLevel::Good : percent >= 60 ? MapHeatLevel::Fair : MapHeatLevel::Poor, percent};
    }
    // Unsupported measurements and absent observations are not zero or failures.
    return {};
}
