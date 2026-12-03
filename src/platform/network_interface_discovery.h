#pragma once

#include <QHostAddress>
#include <QString>
#include <QVector>

#include <optional>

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
    static bool isSupportedIpv4Address(const QHostAddress &address, int prefixLength);
};
