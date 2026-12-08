#pragma once

#include <QHostAddress>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QVector>

#include <optional>

enum class DiscoveryMethod
{
    Icmp,
    Arp,
    ReverseDns,
    TcpConnect,
    Udp,
    Mdns,
    Ssdp
};

enum class DiscoveryProvider
{
    Icmp,
    ActiveArp,
    NeighborCache,
    Mdns,
    Ssdp,
    ReverseDns,
    TcpConnect,
    Udp
};

DiscoveryProvider discoveryProviderFor(DiscoveryMethod method);

enum class DeviceReachability
{
    Unknown,
    Reachable
};

enum class NeighborCacheState
{
    Unknown,
    Reachable,
    Stale,
    Delay,
    Probe,
    Failed,
    Incomplete,
    Permanent,
    NoArp,
    Unreachable
};

bool isValidUnicastMacAddress(const QString &value);

struct DeviceObservation
{
    QHostAddress address;
    DiscoveryMethod method{DiscoveryMethod::Icmp};
    QString hostname;
    QString macAddress;
    QString vendor;
    std::optional<double> latencyMs{};
    // True only when this observation provides positive current liveness evidence.
    bool reachable{false};
    QDateTime observedUtc;
    // Explicit source provider when a method can be produced by multiple collectors.
    std::optional<DiscoveryProvider> provider;
    // OS neighbor-cache read time/state are not the device's last-seen time.
    QDateTime neighborCacheReadUtc;
    std::optional<NeighborCacheState> neighborState;
};

struct Device
{
    QHostAddress address;
    QString hostname;
    QString macAddress;
    QString vendor;
    std::optional<double> latencyMs{};
    QVector<DiscoveryMethod> discoveryMethods;
    // Last positive or metadata observation time for each independent provider.
    QMap<DiscoveryProvider, QDateTime> providerLastObservedUtc;
    DeviceReachability reachability{DeviceReachability::Unknown};
    QDateTime lastObservedUtc;
    bool notObservedInLatestScan{false};

    // Identity evidence has its own provenance and age; it is not liveness.
    QDateTime hostnameObservedUtc;
    QDateTime macAddressObservedUtc;
    QDateTime vendorObservedUtc;
    std::optional<DiscoveryMethod> hostnameSource;
    std::optional<DiscoveryMethod> macAddressSource;
    std::optional<DiscoveryMethod> vendorSource;
    QDateTime neighborCacheReadUtc;
    std::optional<NeighborCacheState> neighborState;
};

class DeviceRegistry final
{
public:
    // Merges partial observations by IPv4 address. Missing fields never erase
    // information collected by another discovery method.
    bool merge(const DeviceObservation &observation, QString &error);

    // Replace a previously validated observation snapshot (including negative state).
    void replace(const Device &device);
    bool remove(const QHostAddress &address);
    const Device *find(const QHostAddress &address) const;
    QVector<Device> snapshot() const;
    qsizetype size() const;
    bool isEmpty() const;
    void clear();

private:
    QMap<quint32, Device> m_devices;
};
