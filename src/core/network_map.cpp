#include "network_map.h"

#include <QAbstractSocket>
#include <QMap>
#include <algorithm>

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
