#pragma once

#include "device.h"
#include <QSet>

// A logical address grouping, not a claim of physical network topology.
enum class MapStatusFilter { All, Reachable, Unknown };

struct NetworkMapGroup
{
    QHostAddress network;
    int prefixLength{24};
    QVector<Device> devices;
    QString cidr() const;
};

class NetworkMapModel
{
public:
    static QVector<NetworkMapGroup> groups(const QVector<Device> &devices,
                                           const QHostAddress &scope, int prefix,
                                           const QString &query = {},
                                           MapStatusFilter filter = MapStatusFilter::All);
    static bool matches(const Device &device, const QString &query, MapStatusFilter filter);
};
