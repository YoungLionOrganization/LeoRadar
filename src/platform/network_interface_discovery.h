#pragma once

#include <QHostAddress>
#include <QString>
#include <QVector>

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
    static bool isSupportedIpv4Address(const QHostAddress &address, int prefixLength);
};
