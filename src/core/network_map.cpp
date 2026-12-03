#include "network_map.h"

#include <QAbstractSocket>
#include <QMap>
#include <algorithm>
#include <cmath>
#include <QRegularExpression>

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

QString NetworkSecurityModel::identity(const Device &device)
{
    const QString mac = device.macAddress.trimmed().toLower().replace('-', ':');
    static const QRegularExpression valid(QStringLiteral("^[0-9a-f]{2}(:[0-9a-f]{2}){5}$"));
    if (!valid.match(mac).hasMatch() || mac == QStringLiteral("00:00:00:00:00:00")
        || (mac.left(2).toUInt(nullptr, 16) & 1u)) return {};
    return mac;
}

MapDeviceAssessment NetworkSecurityModel::classify(const Device &device, bool localAddress)
{
    using K = MapDeviceKind;
    MapDeviceAssessment result;
    result.localAddressEvidence = localAddress;
    // Ignore DNS suffixes: only the host label describes the device.
    QString hostname = device.hostname.trimmed().toLower().section('.', 0, 0);
    hostname.replace(QRegularExpression(QStringLiteral("[_\\s]+")), QStringLiteral("-"));
    const QString vendor = device.vendor.toLower();
    struct Rule { K kind; const char *pattern; };
    static const Rule rules[] = {
        {K::Nas, "nas|synology|qnap|truenas|freenas"},
        {K::Printer, "printer|print|laserjet|deskjet|epson|brother"},
        {K::Camera, "camera|ipcam|webcam|reolink|hikvision|dahua"},
        {K::AccessPoint, "access[-_ ]?point|ap|unifi[-_ ]?ap"},
        {K::Router, "router|gateway|openwrt|mikrotik"},
        {K::Switch, "switch"},
        {K::VirtualMachine, "vm|virtualbox|vmware|qemu|hyperv|hyper-v"},
        {K::Tablet, "ipad[a-z0-9]*|tablet|(?:xiaomi|redmi|oppo|oneplus|realme|honor|lenovo|huawei)[- ]?pad[a-z0-9]*|galaxy[- ]?tab[a-z0-9]*|matepad[a-z0-9]*|kindle"},
        {K::Phone, "iphone[a-z0-9]*|android[a-z0-9]*|phone|pixel[0-9]*|galaxy[- ]?(?!tab)[aszmf][0-9]+[a-z0-9]*|redmi[- ]?(?!pad)(?:note|k[0-9]|[0-9])[a-z0-9]*|oppo[- ]?[afkr][0-9]+[a-z0-9]*|oppo[- ]?(?:reno|find)[a-z0-9]*|tecno[- ]?(?:spark|camon|pova|phantom|pop)[a-z0-9]*|infinix[- ]?(?:hot|note|zero|smart|gt)[a-z0-9]*|poco[- ]?[xfcm][0-9]+[a-z0-9]*|realme[- ]?[0-9]+[a-z0-9]*|oneplus[- ]?(?:nord|[0-9]+)[a-z0-9]*"},
        {K::Television, "smart[- ]?tv|tv[0-9]*|chromecast|roku|bravia|android[- ]?tv|fire[- ]?tv"},
        {K::Server, "server|proxmox|pve"},
        {K::IoT, "esp32[a-z0-9]*|esp8266[a-z0-9]*|tasmota|shelly[a-z0-9]*|sensor[0-9]*|smart[- ]?plug|iot"},
        {K::Computer, "desktop[0-9]*|laptop[0-9]*|workstation[0-9]*|macbook[a-z0-9]*|thinkpad[a-z0-9]*|pc[0-9]*|imac[a-z0-9]*|ubuntu|debian|fedora|cachyos|archlinux"}
    };
    static const auto compiledRules = [] {
        QVector<QRegularExpression> patterns;
        for (const auto &rule : rules)
            patterns.append(QRegularExpression(QStringLiteral("(?:^|[^a-z0-9])(?:%1)(?:[^a-z0-9]|$)")
                .arg(QString::fromLatin1(rule.pattern))));
        return patterns;
    }();
    for (qsizetype i = 0; i < compiledRules.size(); ++i) {
        const auto &rule = rules[i];
        if (!compiledRules.at(i).match(hostname).hasMatch()) continue;
        if (result.kind == K::Tablet && rule.kind == K::Phone) continue;
        if (result.kind == K::Phone && rule.kind == K::Television
            && hostname.contains(QStringLiteral("android-tv"))) {
            result.kind = K::Television;
            continue;
        }
        if (result.kind != K::Unknown && result.kind != rule.kind) return {};
        result.kind = rule.kind;
        result.hostnameEvidence = true;
        result.confidence = MapDeviceConfidence::Medium;
    }
    static const QRegularExpression mobileBrand(QStringLiteral("^(?:oppo|tecno|infinix|realme|oneplus|redmi)(?:-|$)"));
    if (result.kind == K::Unknown && mobileBrand.match(hostname).hasMatch()) {
        result.kind = K::Phone;
        result.hostnameEvidence = true;
        result.confidence = MapDeviceConfidence::Low;
    }
    // Manufacturer strings are hints only. General-purpose vendors are not device types.
    static const Rule vendorRules[] = {
        {K::Printer, "epson|brother|lexmark"},
        {K::Nas, "synology|qnap"},
        {K::Camera, "hikvision|dahua|reolink"},
        {K::VirtualMachine, "vmware|virtualbox"},
        {K::IoT, "espressif"}
    };
    for (const auto &rule : vendorRules) {
        if (!QRegularExpression(QString::fromLatin1(rule.pattern)).match(vendor).hasMatch()) continue;
        if (result.kind != K::Unknown && result.kind != rule.kind) return {};
        result.kind = rule.kind;
        result.vendorEvidence = true;
        if (!result.hostnameEvidence) result.confidence = MapDeviceConfidence::Low;
    }
    if (result.kind == K::Unknown && localAddress) {
        result.kind = K::Computer;
        result.confidence = MapDeviceConfidence::Low;
    }
    return result;
}

QMap<quint32, MapDeviceAssessment> NetworkSecurityModel::assess(const QVector<Device> &devices,
    const QVector<Device> &baseline, bool hasBaseline, const QSet<QString> &trusted, const QSet<QString> &localAddresses)
{
    QMap<quint32, QString> oldAddresses;
    QSet<QString> oldIdentities;
    QMap<QString, QSet<quint32>> currentAddresses;
    for (const auto &d : baseline) {
        const auto mac = identity(d);
        oldAddresses.insert(d.address.toIPv4Address(), mac);
        if (!mac.isEmpty()) oldIdentities.insert(mac);
    }
    for (const auto &d : devices) {
        const auto mac = identity(d);
        if (!mac.isEmpty()) currentAddresses[mac].insert(d.address.toIPv4Address());
    }
    QMap<quint32, MapDeviceAssessment> result;
    for (const auto &d : devices) {
        if (d.address.protocol() != QAbstractSocket::IPv4Protocol) continue;
        auto assessment = classify(d, localAddresses.contains(d.address.toString()));
        const auto ip = d.address.toIPv4Address();
        const auto mac = identity(d);
        assessment.trusted = !mac.isEmpty() && trusted.contains(mac);
        assessment.multipleAddresses = !mac.isEmpty() && currentAddresses.value(mac).size() > 1;
        if (hasBaseline) {
            const bool oldIp = oldAddresses.contains(ip);
            const auto oldMac = oldAddresses.value(ip);
            assessment.addressReassigned = oldIp && !oldMac.isEmpty() && !mac.isEmpty() && oldMac != mac;
            assessment.newlyObserved = !mac.isEmpty() && oldIdentities.contains(mac) ? false
                : !oldIp || assessment.addressReassigned;
        }
        result.insert(ip, assessment);
    }
    return result;
}
