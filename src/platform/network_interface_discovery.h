#pragma once

#include <QHostAddress>
#include <QString>
#include <QVector>

#include <optional>

struct IcmpInterfaceBinding
{
    int interfaceIndex{0};
    QString interfaceName;
    QHostAddress sourceAddress;
};

// Injectable snapshot of an interface, allowing deterministic multi-NIC tests.
struct IcmpInterfaceCandidate
{
    int interfaceIndex{0};
    QString interfaceName;
    bool isUp{false};
    bool isRunning{false};
    bool isLoopback{false};
    QVector<QHostAddress> ipv4Addresses;
};

struct NetworkInterfaceInfo
{
    int interfaceIndex{0};
    QString name;
    QHostAddress address;
    int prefixLength{0};

    QString cidr() const;
    QString stableId() const;
    QString displayLabel() const;
};

class NetworkInterfaceDiscovery final
{
public:
    static QVector<NetworkInterfaceInfo> activeIpv4Interfaces();
    // Resolves the OS-selected egress interface without sending a UDP datagram.
    static std::optional<int> routeInterfaceIndex(const QHostAddress &destination);
    // Captures the OS-selected egress interface and source address without sending traffic.
    static std::optional<IcmpInterfaceBinding> routeIcmpBinding(const QHostAddress &destination);
    static bool sameRouteBinding(const IcmpInterfaceBinding &left,
                                 const IcmpInterfaceBinding &right);
    static bool isSupportedIpv4Address(const QHostAddress &address, int prefixLength);
    // Resolves a selected interface and a source address inside the requested scan CIDR.
    // Returns false rather than allowing the operating system to choose another route.
    static bool resolveIcmpBinding(int interfaceIndex,
                                   const QHostAddress &network,
                                   int prefixLength,
                                   IcmpInterfaceBinding &binding,
                                   QString &error);
    // Pure resolver used by production discovery and overlapping-subnet tests.
    static bool resolveIcmpBinding(const QVector<IcmpInterfaceCandidate> &interfaces,
                                   int interfaceIndex,
                                   const QHostAddress &network,
                                   int prefixLength,
                                   IcmpInterfaceBinding &binding,
                                   QString &error);
};
