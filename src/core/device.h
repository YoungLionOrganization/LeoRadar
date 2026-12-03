#pragma once

#include <QHostAddress>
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

enum class DeviceReachability
{
    Unknown,
    Reachable
};

struct DeviceObservation
{
    QHostAddress address;
    DiscoveryMethod method{DiscoveryMethod::Icmp};
    QString hostname;
    QString macAddress;
    QString vendor;
    std::optional<double> latencyMs{};
    bool reachable{false};
};

struct Device
{
    QHostAddress address;
    QString hostname;
    QString macAddress;
    QString vendor;
    std::optional<double> latencyMs{};
    QVector<DiscoveryMethod> discoveryMethods;
    DeviceReachability reachability{DeviceReachability::Unknown};
};

class DeviceRegistry final
{
public:
    // Merges partial observations by IPv4 address. Missing fields never erase
    // information collected by another discovery method.
    bool merge(const DeviceObservation &observation, QString &error);

    const Device *find(const QHostAddress &address) const;
    QVector<Device> snapshot() const;
    qsizetype size() const;
    bool isEmpty() const;
    void clear();

private:
    QMap<quint32, Device> m_devices;
};
