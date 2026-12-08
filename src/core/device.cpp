#include "device.h"
#include <QCoreApplication>

#include <QAbstractSocket>
#include <QStringList>
#include <QRegularExpression>

#include <cmath>

namespace {
QString normalizedMacAddress(const QString &value)
{
    QString mac = value.trimmed().toLower();
    mac.replace('-', ':');
    return mac;
}

bool isValidMacAddress(const QString &value)
{
    static const QRegularExpression expression(
        QStringLiteral("^[0-9a-f]{2}(:[0-9a-f]{2}){5}$"));
    if (!expression.match(value).hasMatch())
        return false;

    const QStringList octets = value.split(':');
    bool firstOctetOk = false;
    const uint firstOctet = octets.constFirst().toUInt(&firstOctetOk, 16);
    if (!firstOctetOk || (firstOctet & 0x01u) != 0u)
        return false;

    bool allZero = true;
    bool allOnes = true;
    for (const QString &octet : octets) {
        bool ok = false;
        const uint byte = octet.toUInt(&ok, 16);
        if (!ok)
            return false;
        allZero = allZero && byte == 0u;
        allOnes = allOnes && byte == 0xFFu;
    }
    return !allZero && !allOnes;
}

bool isValidDiscoveryMethod(DiscoveryMethod method)
{
    switch (method) {
    case DiscoveryMethod::Icmp:
    case DiscoveryMethod::Arp:
    case DiscoveryMethod::ReverseDns:
    case DiscoveryMethod::TcpConnect:
    case DiscoveryMethod::Udp:
    case DiscoveryMethod::Mdns:
    case DiscoveryMethod::Ssdp:
        return true;
    }
    return false;
}
}

bool isValidUnicastMacAddress(const QString &value)
{
    return isValidMacAddress(normalizedMacAddress(value));
}

DiscoveryProvider discoveryProviderFor(DiscoveryMethod method)
{
    switch (method) {
    case DiscoveryMethod::Icmp: return DiscoveryProvider::Icmp;
    case DiscoveryMethod::Arp: return DiscoveryProvider::NeighborCache;
    case DiscoveryMethod::ReverseDns: return DiscoveryProvider::ReverseDns;
    case DiscoveryMethod::TcpConnect: return DiscoveryProvider::TcpConnect;
    case DiscoveryMethod::Udp: return DiscoveryProvider::Udp;
    case DiscoveryMethod::Mdns: return DiscoveryProvider::Mdns;
    case DiscoveryMethod::Ssdp: return DiscoveryProvider::Ssdp;
    }
    return DiscoveryProvider::Icmp;
}

bool DeviceRegistry::merge(const DeviceObservation &observation, QString &error)
{
    error.clear();

    const QHostAddress &address = observation.address;
    if (address.protocol() != QAbstractSocket::IPv4Protocol
        || address.isNull() || address.isLoopback() || address.isMulticast()
        || address == QHostAddress::AnyIPv4 || address == QHostAddress::Broadcast) {
        error = QCoreApplication::translate("LeoRadar", "Cihaz kaydı için geçerli bir tek noktaya yayın IPv4 adresi gerekir.");
        return false;
    }

    if (!isValidDiscoveryMethod(observation.method)) {
        error = QCoreApplication::translate("LeoRadar", "Cihaz kaydı için geçerli bir keşif yöntemi belirtilmelidir.");
        return false;
    }

    const QString mac = normalizedMacAddress(observation.macAddress);
    if (!mac.isEmpty() && !isValidMacAddress(mac)) {
        error = QCoreApplication::translate("LeoRadar", "MAC adresi geçersiz. Altı oktetli hexadecimal biçim kullanın.");
        return false;
    }

    if (observation.latencyMs
        && (!std::isfinite(*observation.latencyMs) || *observation.latencyMs < 0.0)) {
        error = QCoreApplication::translate("LeoRadar", "Gecikme değeri sonlu ve sıfırdan küçük olmayan bir sayı olmalıdır.");
        return false;
    }

    const quint32 key = address.toIPv4Address();
    auto it = m_devices.find(key);
    if (it == m_devices.end()) {
        Device device;
        device.address = address;
        it = m_devices.insert(key, device);
    }

    Device &device = it.value();
    const QDateTime observedUtc = observation.observedUtc.isValid()
        ? observation.observedUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const bool cacheOnlyNeighborObservation = observation.method == DiscoveryMethod::Arp
        && observation.neighborCacheReadUtc.isValid() && !observation.reachable;
    if (!observation.hostname.trimmed().isEmpty()) {
        device.hostname = observation.hostname.trimmed();
        device.hostnameObservedUtc = observedUtc;
        device.hostnameSource = observation.method;
    }
    if (!mac.isEmpty()) {
        device.macAddress = mac;
        if (!cacheOnlyNeighborObservation)
            device.macAddressObservedUtc = observedUtc;
        device.macAddressSource = observation.method;
    }
    if (!observation.vendor.trimmed().isEmpty()) {
        device.vendor = observation.vendor.trimmed();
        if (!cacheOnlyNeighborObservation)
            device.vendorObservedUtc = observedUtc;
        device.vendorSource = observation.method;
    }
    if (observation.neighborCacheReadUtc.isValid())
        device.neighborCacheReadUtc = observation.neighborCacheReadUtc.toUTC();
    if (observation.neighborState.has_value())
        device.neighborState = observation.neighborState;
    if (observation.latencyMs)
        device.latencyMs = observation.latencyMs;
    if (!device.discoveryMethods.contains(observation.method))
        device.discoveryMethods.append(observation.method);
    const DiscoveryProvider provider = observation.provider.value_or(
        discoveryProviderFor(observation.method));
    device.providerLastObservedUtc.insert(provider, observedUtc);
    if (observation.reachable)
        device.reachability = DeviceReachability::Reachable;

    return true;
}

void DeviceRegistry::replace(const Device &device)
{
    if (device.address.protocol()==QAbstractSocket::IPv4Protocol && !device.address.isNull())
        m_devices.insert(device.address.toIPv4Address(),device);
}

bool DeviceRegistry::remove(const QHostAddress &address)
{
    if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isNull())
        return false;
    return m_devices.remove(address.toIPv4Address()) > 0;
}

const Device *DeviceRegistry::find(const QHostAddress &address) const
{
    if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isNull())
        return nullptr;

    const auto it = m_devices.constFind(address.toIPv4Address());
    return it == m_devices.cend() ? nullptr : &it.value();
}

QVector<Device> DeviceRegistry::snapshot() const
{
    QVector<Device> devices;
    devices.reserve(m_devices.size());
    for (auto it = m_devices.cbegin(); it != m_devices.cend(); ++it)
        devices.append(it.value());
    return devices;
}

qsizetype DeviceRegistry::size() const
{
    return m_devices.size();
}

bool DeviceRegistry::isEmpty() const
{
    return m_devices.isEmpty();
}

void DeviceRegistry::clear()
{
    m_devices.clear();
}
