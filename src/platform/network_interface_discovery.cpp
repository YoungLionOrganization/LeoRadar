#include "network_interface_discovery.h"

#include <QAbstractSocket>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QCoreApplication>
#include <QUdpSocket>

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

std::optional<IcmpInterfaceBinding> NetworkInterfaceDiscovery::routeIcmpBinding(
    const QHostAddress &destination)
{
    if (destination.protocol() != QAbstractSocket::IPv4Protocol
        || destination.isNull()
        || destination.isMulticast()
        || destination == QHostAddress::AnyIPv4
        || destination == QHostAddress::Broadcast)
        return std::nullopt;

    // A UDP connect selects a route and local source address; no datagram is
    // sent unless write()/writeDatagram() is called.
    QUdpSocket socket;
    socket.connectToHost(destination, 9);
    if (socket.state() != QAbstractSocket::ConnectedState
        && !socket.waitForConnected(1000))
        return std::nullopt;

    const QHostAddress localAddress = socket.localAddress();
    if (localAddress.isNull() || localAddress == QHostAddress::AnyIPv4)
        return std::nullopt;

    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        if (interface.index() <= 0)
            continue;
        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            if (entry.ip() != localAddress)
                continue;
            const auto flags = interface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp)
                || !flags.testFlag(QNetworkInterface::IsRunning)
                || interface.name().trimmed().isEmpty())
                return std::nullopt;
            IcmpInterfaceBinding binding;
            binding.interfaceIndex = interface.index();
            binding.interfaceName = interface.name();
            binding.sourceAddress = localAddress;
            return binding;
        }
    }

    return std::nullopt;
}

std::optional<int> NetworkInterfaceDiscovery::routeInterfaceIndex(
    const QHostAddress &destination)
{
    const auto binding = routeIcmpBinding(destination);
    if (!binding)
        return std::nullopt;
    return binding->interfaceIndex;
}

bool NetworkInterfaceDiscovery::sameRouteBinding(
    const IcmpInterfaceBinding &left, const IcmpInterfaceBinding &right)
{
    return left.interfaceIndex > 0
        && left.interfaceIndex == right.interfaceIndex
        && !left.interfaceName.isEmpty()
        && left.interfaceName == right.interfaceName
        && !left.sourceAddress.isNull()
        && left.sourceAddress == right.sourceAddress;
}

bool NetworkInterfaceDiscovery::resolveIcmpBinding(
    int interfaceIndex,
    const QHostAddress &network,
    int prefixLength,
    IcmpInterfaceBinding &binding,
    QString &error)
{
    QVector<IcmpInterfaceCandidate> candidates;
    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        const auto flags = interface.flags();
        IcmpInterfaceCandidate candidate;
        candidate.interfaceIndex = interface.index();
        candidate.interfaceName = interface.name();
        candidate.isUp = flags.testFlag(QNetworkInterface::IsUp);
        candidate.isRunning = flags.testFlag(QNetworkInterface::IsRunning);
        candidate.isLoopback = flags.testFlag(QNetworkInterface::IsLoopBack);
        for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
            const QHostAddress address = entry.ip();
            if (address.protocol() == QAbstractSocket::IPv4Protocol)
                candidate.ipv4Addresses.append(address);
        }
        candidates.append(std::move(candidate));
    }

    return resolveIcmpBinding(candidates, interfaceIndex, network, prefixLength,
                              binding, error);
}

bool NetworkInterfaceDiscovery::resolveIcmpBinding(
    const QVector<IcmpInterfaceCandidate> &interfaces,
    int interfaceIndex,
    const QHostAddress &network,
    int prefixLength,
    IcmpInterfaceBinding &binding,
    QString &error)
{
    binding = {};
    error.clear();

    // A zero index is used by custom-CIDR scans, whose route is not pinned yet.
    if (interfaceIndex == 0)
        return true;

    if (interfaceIndex < 0
        || network.protocol() != QAbstractSocket::IPv4Protocol
        || prefixLength < 20 || prefixLength > 30) {
        error = QCoreApplication::translate("LeoRadar", "ICMP arayüz kapsamı geçersiz.");
        return false;
    }

    const auto selected = std::find_if(
        interfaces.cbegin(), interfaces.cend(),
        [interfaceIndex](const IcmpInterfaceCandidate &candidate) {
            return candidate.interfaceIndex == interfaceIndex;
        });
    if (selected == interfaces.cend()
        || !selected->isUp || !selected->isRunning || selected->isLoopback
        || selected->interfaceName.trimmed().isEmpty()) {
        error = QCoreApplication::translate("LeoRadar", "Seçilen ağ arayüzü artık kullanılabilir değil.");
        return false;
    }

    for (const QHostAddress &address : selected->ipv4Addresses) {
        if (address.isNull() || address.isLoopback()
            || !address.isInSubnet(network, prefixLength))
            continue;

        binding.interfaceIndex = selected->interfaceIndex;
        binding.interfaceName = selected->interfaceName;
        binding.sourceAddress = address;
        return true;
    }

    error = QCoreApplication::translate("LeoRadar", "Seçilen ağ arayüzünde tarama ağıyla eşleşen IPv4 kaynak adresi bulunamadı.");
    return false;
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
