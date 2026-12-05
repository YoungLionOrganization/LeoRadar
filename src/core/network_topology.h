#pragma once
#include "physical_location.h"
#include <QSet>

enum class TopologyEvidence { Logical, Route, WifiAssociation, Lldp, Cdp, SwitchFdb, Stale };

struct TopologyRoute {
    QHostAddress gateway;
    QString interfaceName;
    quint32 metric{};
};

struct TopologyNeighbor {
    QString interfaceName, mac, port;
    TopologyEvidence evidence{TopologyEvidence::Lldp};
};

struct TopologyLink {
    QString from, to;
    TopologyEvidence evidence{TopologyEvidence::Logical};
    QString detail;
};

struct TopologyGraph {
    QMap<QString, Device> devices; // IPv4 string
    QMap<QString, QString> infrastructure; // synthetic node id -> display label
    QVector<TopologyLink> links;
};

class NetworkTopology final
{
public:
    // Current OS routing table, read-only. Returns usable IPv4 default routes.
    static QVector<TopologyRoute> defaultRoutes();
    // Linux /proc/net/route parser retained for deterministic unit tests.
    static QVector<TopologyRoute> linuxDefaultRoutes(const QByteArray &data);
    static QVector<TopologyNeighbor> localNeighbors(const QByteArray &data);
    static TopologyGraph build(const QVector<Device> &devices, const QHostAddress &scope, int prefix,
        const QString &interfaceName, const QSet<QString> &localAddresses,
        const QVector<TopologyRoute> &routes,
        const QMap<QString, WirelessAssociation> &localLinks,
        const QMap<QString, WirelessAssociation> &routerLinks, const QString &routerSource,
        const QJsonObject &external, const QDateTime &now, bool historical = false, const QVector<TopologyNeighbor> &neighbors = {});
};
