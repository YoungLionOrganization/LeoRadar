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

QVector<HistoryEntry> NetworkTimeMachine::timeline(const QVector<HistoryEntry> &entries)
{
    auto sorted = entries;
    std::stable_sort(sorted.begin(), sorted.end(), [](const HistoryEntry &a, const HistoryEntry &b) {
        return a.startedUtc < b.startedUtc;
    });
    return sorted;
}

bool NetworkTimeMachine::complete(const HistoryEntry &entry)
{
    return !entry.report.cancelled && entry.report.error.isEmpty()
        && entry.report.totalTargets > 0 && entry.report.completedTargets == entry.report.totalTargets;
}

bool NetworkTimeMachine::sameScope(const HistoryEntry &a, const HistoryEntry &b)
{
    return a.request.network == b.request.network
        && a.request.prefixLength == b.request.prefixLength
        && a.request.interfaceIndex == b.request.interfaceIndex
        && a.adapter == b.adapter;
}

MapReplayFrame NetworkTimeMachine::frame(const QVector<HistoryEntry> &timeline, int index)
{
    MapReplayFrame result;
    if (index < 0 || index >= timeline.size()) return result;
    const auto &current = timeline.at(index);
    result.seen = current.devices;
    if (!complete(current)) return result;
    const HistoryEntry *previous = nullptr;
    for (int i = index - 1; i >= 0; --i) {
        if (complete(timeline.at(i)) && sameScope(current, timeline.at(i))) {
            previous = &timeline.at(i);
            break;
        }
    }
    if (!previous) return result;
    result.comparable = true;
    result.previousCount = int(previous->devices.size());
    const auto mac = [](const Device &d) {
        return d.macAddress.trimmed().toLower().replace('-', ':');
    };
    QMap<QString, int> oldMacCount, newMacCount, oldByMac;
    QMap<quint32, int> oldByIp;
    for (int i = 0; i < previous->devices.size(); ++i) {
        const auto &d = previous->devices.at(i);
        if (!mac(d).isEmpty()) { ++oldMacCount[mac(d)]; oldByMac[mac(d)] = i; }
        oldByIp[d.address.toIPv4Address()] = i;
    }
    for (const auto &d : current.devices)
        if (!mac(d).isEmpty()) ++newMacCount[mac(d)];
    QSet<int> used;
    QVector<int> matches(current.devices.size(), -1);
    // Reserve unique MAC matches before any IP fallback; DHCP moves may swap IPs.
    for (int i = 0; i < current.devices.size(); ++i) {
        const auto key = mac(current.devices.at(i));
        if (!key.isEmpty() && oldMacCount.value(key) == 1 && newMacCount.value(key) == 1) {
            matches[i] = oldByMac.value(key);
            used.insert(matches[i]);
        }
    }
    for (int i = 0; i < current.devices.size(); ++i) {
        const auto &d = current.devices.at(i);
        if (matches[i] < 0) {
            const int candidate = oldByIp.value(d.address.toIPv4Address(), -1);
            if (candidate >= 0 && !used.contains(candidate)) {
                const auto oldMac = mac(previous->devices.at(candidate));
                if (oldMac.isEmpty() || mac(d).isEmpty() || oldMac == mac(d)) {
                    matches[i] = candidate;
                    used.insert(candidate);
                }
            }
        }
        if (matches[i] < 0) { result.added.append(d); continue; }
        const auto &old = previous->devices.at(matches[i]);
        MapReplayChange change;
        change.previous = old;
        change.current = d;
        change.ipChanged = old.address != d.address;
        change.hostnameChanged = old.hostname != d.hostname;
        change.reachabilityChanged = old.reachability != d.reachability;
        if (old.latencyMs && d.latencyMs && std::isfinite(*old.latencyMs) && std::isfinite(*d.latencyMs)
            && *old.latencyMs >= 0 && *d.latencyMs >= 0)
            change.latencyDeltaMs = *d.latencyMs - *old.latencyMs;
        if (change.ipChanged || change.hostnameChanged || change.reachabilityChanged
            || (change.latencyDeltaMs && std::abs(*change.latencyDeltaMs) >= 1.0))
            result.changed.insert(d.address.toIPv4Address(), change);
    }
    for (int i = 0; i < previous->devices.size(); ++i)
        if (!used.contains(i)) result.missing.append(previous->devices.at(i));
    return result;
}

QVector<Device> NetworkTimeMachine::devices(const MapReplayFrame &frame, MapReplayFilter filter)
{
    switch (filter) {
    case MapReplayFilter::Seen: return frame.seen;
    case MapReplayFilter::Added: return frame.added;
    case MapReplayFilter::Missing: return frame.missing;
    case MapReplayFilter::Changed: {
        QVector<Device> result;
        for (const auto &change : frame.changed) result.append(change.current);
        return result;
    }
    }
    return {};
}
