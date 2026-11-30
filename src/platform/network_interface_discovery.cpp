#include "network_interface_discovery.h"

#include <QAbstractSocket>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>

#include <algorithm>
#include <utility>

QString NetworkInterfaceInfo::cidr() const
{
    return address.toString() + "/" + QString::number(prefixLength);
}

QString NetworkInterfaceInfo::stableId() const
{
    return QString::number(interfaceIndex) + ":" + cidr();
}

QString NetworkInterfaceInfo::displayLabel() const
{
    return QString("%1  ·  %2").arg(name, cidr());
}

bool NetworkInterfaceDiscovery::isSupportedIpv4Address(
    const QHostAddress &address, int prefixLength)
{
    if (address.protocol() != QAbstractSocket::IPv4Protocol
        || address.isNull()
        || address.isLoopback()
        || address.isLinkLocal()
        || address.isMulticast()
        || prefixLength < 20
        || prefixLength > 30)
        return false;

    bool conversionOk = false;
    const quint32 ipv4 = address.toIPv4Address(&conversionOk);
    return conversionOk && ipv4 != 0u && ipv4 != 0xFFFFFFFFu;
}

QVector<NetworkInterfaceInfo> NetworkInterfaceDiscovery::activeIpv4Interfaces()
{
    QVector<NetworkInterfaceInfo> interfaces;

    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        const QNetworkInterface::InterfaceFlags flags = interface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp)
            || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)
            || interface.index() <= 0)
            continue;

        QString name = interface.name().trimmed();
        if (name.isEmpty())
            name = interface.humanReadableName().trimmed();
        if (name.isEmpty())
            name = QStringLiteral("Interface %1").arg(interface.index());

        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            const QHostAddress address = entry.ip();
            const int prefixLength = entry.prefixLength();
            if (!isSupportedIpv4Address(address, prefixLength))
                continue;

            NetworkInterfaceInfo info;
            info.interfaceIndex = interface.index();
            info.name = name;
            info.address = address;
            info.prefixLength = prefixLength;
            interfaces.append(std::move(info));
        }
    }

    std::sort(interfaces.begin(), interfaces.end(),
              [](const NetworkInterfaceInfo &left, const NetworkInterfaceInfo &right) {
                  if (left.interfaceIndex != right.interfaceIndex)
                      return left.interfaceIndex < right.interfaceIndex;
                  return left.address.toIPv4Address() < right.address.toIPv4Address();
              });

    return interfaces;
}
