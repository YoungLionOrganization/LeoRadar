#include "network_topology.h"
#include "network_map.h"
#include <QJsonArray>
#include <QStringList>
#include <QRegularExpression>
#include <algorithm>

namespace {
QString macKey(const QString &mac) { Device d; d.macAddress=mac; return NetworkSecurityModel::identity(d); }
QString subnetId(const QHostAddress &scope,int prefix) { return QStringLiteral("subnet:")+scope.toString()+QLatin1Char('/')+QString::number(prefix); }
}

QVector<TopologyRoute> NetworkTopology::linuxDefaultRoutes(const QByteArray &data)
{
    QVector<TopologyRoute> result;
    if (data.size()>1024*1024) return result;
    for (const auto &line:QString::fromLatin1(data).split('\n')) {
        const auto fields=line.simplified().split(' ');
        if (fields.size()<8 || fields.at(1)!=QStringLiteral("00000000") || fields.at(7)!=QStringLiteral("00000000")) continue;
        bool ok=false, flagsOk=false, metricOk=false;
        const quint32 raw=fields.at(2).toUInt(&ok,16),flags=fields.at(3).toUInt(&flagsOk,16),metric=fields.at(6).toUInt(&metricOk);
        if (!ok || !flagsOk || !metricOk || (flags&3u)!=3u || (flags&0x200u) || raw==0) continue;
        const quint32 address=((raw&0xffu)<<24)|((raw&0xff00u)<<8)|((raw&0xff0000u)>>8)|((raw&0xff000000u)>>24);
        const QHostAddress gateway(address);
        if (gateway.isLoopback()||gateway.isMulticast()||gateway==QHostAddress::Broadcast) continue;
        result.append({gateway,fields.first(),metric});
    }
    std::sort(result.begin(),result.end(),[](const auto &a,const auto &b) {
        return a.metric==b.metric ? a.interfaceName<b.interfaceName : a.metric<b.metric;
    });
    return result;
}

QVector<TopologyNeighbor> NetworkTopology::localNeighbors(const QByteArray &data)
{
    QVector<TopologyNeighbor> result;
    if (data.size()>1024*1024) return result;
    // lldpcli keyvalue may repeat keys for multiple neighbors on one port.
    // Reject ambiguous groups rather than mix chassis and port fields.
    struct Fields { QMap<QString,QString> values; bool ambiguous{false}; };
    QMap<QString,Fields> interfaces;
    static const QRegularExpression key(QStringLiteral("^lldp\\.(.+)\\.(chassis\\.mac|port\\.ifname|port\\.descr|via)=(.*)$"));
    for (const auto &line:QString::fromUtf8(data).split('\n')) {
        const auto m=key.match(line.trimmed());
        if (!m.hasMatch()) continue;
        auto &fields=interfaces[m.captured(1)];
        const auto field=m.captured(2),value=m.captured(3);
        if (fields.values.contains(field)) fields.ambiguous=true;
        fields.values.insert(field,value);
    }
    for (auto it=interfaces.cbegin();it!=interfaces.cend();++it) {
        if (it->ambiguous) continue;
        const auto mac=macKey(it->values.value(QStringLiteral("chassis.mac")));
        const auto via=it->values.value(QStringLiteral("via")).toUpper();
        if (mac.isEmpty() || (via!=QStringLiteral("LLDP") && !via.startsWith(QStringLiteral("CDP")))) continue;
        result.append({it.key(),mac,it->values.value(QStringLiteral("port.ifname"),
            it->values.value(QStringLiteral("port.descr"))).left(100),
            via==QStringLiteral("LLDP")?TopologyEvidence::Lldp:TopologyEvidence::Cdp});
    }
    return result;
}

TopologyGraph NetworkTopology::build(const QVector<Device> &devices,const QHostAddress &scope,int prefix,
    const QString &interfaceName,const QSet<QString> &localAddresses,const QVector<TopologyRoute> &routes,
    const QMap<QString,WirelessAssociation> &localLinks,const QMap<QString,WirelessAssociation> &routerLinks,
    const QString &routerSource,const QJsonObject &external,const QDateTime &now,bool historical,const QVector<TopologyNeighbor> &neighbors)
{
    TopologyGraph graph;
    if (prefix<20 || prefix>30 || scope.protocol()!=QAbstractSocket::IPv4Protocol) return graph;
    const auto subnet=subnetId(scope,prefix);
    graph.infrastructure.insert(subnet,scope.toString()+QLatin1Char('/')+QString::number(prefix));
    QMap<QString,QStringList> byMac;
    for (const auto &d:devices) {
        if (d.address.protocol()!=QAbstractSocket::IPv4Protocol || !d.address.isInSubnet(scope,prefix)) continue;
        graph.devices.insert(d.address.toString(),d);
    }
    for (auto it=graph.devices.cbegin();it!=graph.devices.cend();++it) {
        const auto mac=NetworkSecurityModel::identity(it.value());
        if (!mac.isEmpty()) byMac[mac].append(it.key());
    }
    const auto resolveMac=[&byMac](const QString &mac) {
        const auto matches=byMac.value(macKey(mac));
        return matches.size()==1?matches.first():QString();
    };
    QSet<QString> linked,seen;
    const auto add=[&](const QString &from,const QString &to,TopologyEvidence evidence,const QString &detail={}) {
        if (from.isEmpty()||to.isEmpty()||from==to) return;
        const QString key=QString::number(int(evidence))+QLatin1Char(':')+(from<to?from+QLatin1Char('|')+to:to+QLatin1Char('|')+from);
        if (seen.contains(key)) return;
        seen.insert(key);
        graph.links.append({from,to,evidence,detail.left(200)});
        if (evidence!=TopologyEvidence::Stale && evidence!=TopologyEvidence::Logical) {
            linked.insert(from); linked.insert(to);
        }
    };
    if (!historical) {
        // Default routes describe this host only, never every client.
        for (const auto &route:routes) {
            if (interfaceName.isEmpty()||route.interfaceName!=interfaceName||!route.gateway.isInSubnet(scope,prefix)) continue;
            const auto ip=route.gateway.toString();
            QString id=ip;
            if (!graph.devices.contains(ip)) {
                id=QStringLiteral("gateway:")+ip;
                graph.infrastructure.insert(id,ip);
            }
            for (const auto &local:localAddresses)
                if (graph.devices.contains(local)) add(local,id,TopologyEvidence::Route,route.interfaceName+QStringLiteral(" · ")+QString::number(route.metric));
        }
        for (auto it=localLinks.cbegin();it!=localLinks.cend();++it) {
            if (!localAddresses.contains(it.key())||!graph.devices.contains(it.key())) continue;
            const auto bssid=macKey(it->accessPoint);
            if (bssid.isEmpty()) continue;
            QString ap=resolveMac(bssid);
            if (ap.isEmpty()) { ap=QStringLiteral("bssid:")+bssid;graph.infrastructure.insert(ap,bssid); }
            add(it.key(),ap,TopologyEvidence::WifiAssociation,it->dbm?QString::number(*it->dbm)+QStringLiteral(" dBm"):QString());
        }
        if (!routerSource.isEmpty())
            for (auto it=routerLinks.cbegin();it!=routerLinks.cend();++it) {
                const auto device=resolveMac(it.key());
                if (device.isEmpty()||it->accessPoint.isEmpty()) continue;
                const auto ap=QStringLiteral("ap:")+routerSource+QLatin1Char('/')+it->accessPoint;
                graph.infrastructure.insert(ap,it->accessPoint);
                add(device,ap,TopologyEvidence::WifiAssociation,it->dbm?QString::number(*it->dbm)+QStringLiteral(" dBm"):QString());
            }
        for (const auto &neighbor:neighbors) {
            if (interfaceName.isEmpty() || neighbor.interfaceName!=interfaceName) continue;
            const auto mac=macKey(neighbor.mac);
            if (mac.isEmpty()) continue;
            QString peer=resolveMac(mac);
            if (peer.isEmpty()) {
                peer=QStringLiteral("neighbor:")+mac;
                graph.infrastructure.insert(peer,mac);
            }
            for (const auto &local:localAddresses)
                if (graph.devices.contains(local))
                    add(local,peer,neighbor.evidence,neighbor.interfaceName+QStringLiteral(" · ")+neighbor.port);
        }
        // Optional authorized controller snapshot. Resolve only unique observed MACs.
        const auto stamp=QDateTime::fromString(external.value("measuredUtc").toString(),Qt::ISODateWithMs);
        const auto links=external.value("links").toArray();
        if (external.value("schema").toInt()==1 && external.value("scope").toString()==graph.infrastructure.value(subnet)
            && stamp.isValid() && stamp.timeSpec()!=Qt::LocalTime && now.isValid()
            && stamp.msecsTo(now)>=-5000 && stamp.msecsTo(now)<=3600000 && links.size()<=8192) {
            for (const auto &v:links) {
                const auto o=v.toObject();
                const auto kind=o.value("type").toString();
                TopologyEvidence evidence;
                if (kind==QStringLiteral("lldp")) evidence=TopologyEvidence::Lldp;
                else if (kind==QStringLiteral("cdp")) evidence=TopologyEvidence::Cdp;
                else if (kind==QStringLiteral("fdb")) evidence=TopologyEvidence::SwitchFdb;
                else continue;
                const auto from=resolveMac(o.value("fromMac").toString()),to=resolveMac(o.value("toMac").toString());
                QString detail=o.value("port").toString().left(100);
                const int vlan=o.value("vlan").toInt();
                if (vlan>=1 && vlan<=4094) detail+=QStringLiteral(" · VLAN %1").arg(vlan);
                if (stamp.msecsTo(now)>120000) evidence=TopologyEvidence::Stale;
                add(from,to,evidence,detail);
            }
        }
    }
    // Logical subnet membership is not a peer, switch or gateway link.
    for (auto it=graph.devices.cbegin();it!=graph.devices.cend();++it)
        if (!linked.contains(it.key())) add(subnet,it.key(),TopologyEvidence::Logical);
    return graph;
}
