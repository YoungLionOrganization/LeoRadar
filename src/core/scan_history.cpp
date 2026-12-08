#include "scan_history.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QCoreApplication>
#include <QMap>
#include <cmath>
#include <utility>

namespace {
QString trHistory(const char *s) { return QCoreApplication::translate("LeoRadar", s); }
QJsonObject deviceJson(const Device &d)
{
    QJsonArray methods;
    for (auto method : d.discoveryMethods) methods.append(int(method));
    QJsonObject obj{{"ip", d.address.toString()}, {"hostname",d.hostname},
        {"mac",d.macAddress},{"vendor",d.vendor},{"reachable", d.reachability == DeviceReachability::Reachable},
        {"methods", methods}};
    if (d.latencyMs) obj.insert("latencyMs", *d.latencyMs);
    return obj;
}
}

QJsonObject HistoryEntry::toJson() const
{
    QJsonArray items;
    for (const auto &device : devices) items.append(deviceJson(device));
    QJsonObject object{{"id",id},{"startedUtc",startedUtc.toUTC().toString(Qt::ISODateWithMs)},
        {"durationMs",double(durationMs)},{"target",target},{"adapter",adapter},
        {"network",request.network.toString()},{"prefix",request.prefixLength},
        {"timeoutMs",request.timeoutMs},{"concurrency",request.concurrency},
        {"interfaceIndex",request.interfaceIndex},{"dns",request.resolveHostnames},{"neighbors",request.readNeighborTable},{"activeArp",request.activeArp},{"localServices",request.localServices},
        {"completed",int(report.completedTargets)},{"total",int(report.totalTargets)},
        {"cancelled",report.cancelled},{"error",report.error},{"neighborError",report.neighborError},
        {"devices",items}};
    if (pendingDnsLookupsAtSave.has_value())
        object.insert("pendingDnsLookupsAtSave", *pendingDnsLookupsAtSave);
    return object;
}

std::optional<HistoryEntry> HistoryEntry::fromJson(const QJsonObject &o)
{
    HistoryEntry e;
    e.id=o.value("id").toString();
    e.startedUtc=QDateTime::fromString(o.value("startedUtc").toString(),Qt::ISODateWithMs);
    e.durationMs=o.value("durationMs").toInteger(-1);
    e.target=o.value("target").toString();
    e.adapter=o.value("adapter").toString();
    e.request.network=QHostAddress(o.value("network").toString());
    e.request.prefixLength=o.value("prefix").toInt(-1);
    e.request.timeoutMs=o.value("timeoutMs").toInt(-1);
    e.request.concurrency=o.value("concurrency").toInt(-1);
    e.request.interfaceIndex=o.value("interfaceIndex").toInt(0);
    e.request.resolveHostnames=o.value("dns").toBool();
    e.request.readNeighborTable=o.value("neighbors").toBool();
    e.request.activeArp=o.value("activeArp").toBool(false);
    e.request.localServices=o.value("localServices").toBool(false);
    if (o.contains("pendingDnsLookupsAtSave")) {
        const double pending = o.value("pendingDnsLookupsAtSave").toDouble(-1);
        constexpr int maximumPendingLookups = 4104;
        if (!e.request.resolveHostnames || !std::isfinite(pending)
            || pending < 0 || pending > maximumPendingLookups
            || std::floor(pending) != pending) {
            return std::nullopt;
        }
        e.pendingDnsLookupsAtSave = static_cast<int>(pending);
    }
    const int completed=o.value("completed").toInt(-1), total=o.value("total").toInt(-1);
    QString error;
    if (e.id.isEmpty() || !e.startedUtc.isValid() || e.durationMs<0 || e.target.isEmpty()
        || !NetworkScanner::validateRequest(e.request,error) || completed<0 || total<completed
        || total>4094 || !o.value("devices").isArray() || o.value("devices").toArray().size()>4094)
        return std::nullopt;
    e.report.completedTargets=quint32(completed);
    e.report.totalTargets=quint32(total);
    e.report.cancelled=o.value("cancelled").toBool();
    e.report.error=o.value("error").toString();
    e.report.neighborError=o.value("neighborError").toString();
    QSet<quint32> seen;
    for (const auto &value : o.value("devices").toArray()) {
        if (!value.isObject()) return std::nullopt;
        const auto d=value.toObject();
        Device device;
        device.address=QHostAddress(d.value("ip").toString());
        if (device.address.protocol()!=QAbstractSocket::IPv4Protocol
            || !device.address.isInSubnet(e.request.network,e.request.prefixLength)
            || seen.contains(device.address.toIPv4Address())) return std::nullopt;
        seen.insert(device.address.toIPv4Address());
        device.hostname=d.value("hostname").toString();
        device.macAddress=d.value("mac").toString();
        device.vendor=d.value("vendor").toString();
        device.reachability=d.value("reachable").toBool()?DeviceReachability::Reachable:DeviceReachability::Unknown;
        if (d.contains("latencyMs")) {
            const double latency=d.value("latencyMs").toDouble(-1);
            if (!std::isfinite(latency)||latency<0) return std::nullopt;
            device.latencyMs=latency;
        }
        for (const auto &method : d.value("methods").toArray()) {
            const int n=method.toInt(-1);
            if(n<0||n>int(DiscoveryMethod::Ssdp)) return std::nullopt;
            device.discoveryMethods.append(static_cast<DiscoveryMethod>(n));
        }
        e.devices.append(device);
    }
    return e;
}

ScanHistory::ScanHistory(QString path):m_path(std::move(path)) {}

bool ScanHistory::load(QString &error)
{
    error.clear();
    QFile file(m_path);
    if (!file.exists()) return true;
    m_writable=false;
    if (!file.open(QIODevice::ReadOnly)) { error=file.errorString(); return false; }
    if (file.size()>64*1024*1024) { error=trHistory("Geçmiş dosyası geçersiz veya desteklenmiyor."); return false; }
    QJsonParseError parse;
    const auto doc=QJsonDocument::fromJson(file.readAll(),&parse);
    const auto object=doc.object();
    const auto items=object.value("entries").toArray();
    if(parse.error!=QJsonParseError::NoError || object.value("schema").toInt()!=1
        || !object.value("entries").isArray() || items.size()>MaximumEntries) {
        error=trHistory("Geçmiş dosyası geçersiz veya desteklenmiyor."); return false;
    }
    QVector<HistoryEntry> entries;
    QSet<QString> ids;
    for(const auto &item:items) {
        auto e=HistoryEntry::fromJson(item.toObject());
        if(!e || ids.contains(e->id)) { error=trHistory("Geçmiş dosyası geçersiz veya desteklenmiyor."); return false; }
        ids.insert(e->id); entries.append(*e);
    }
    m_entries=std::move(entries); m_writable=true; return true;
}

bool ScanHistory::persist(const QVector<HistoryEntry> &entries, QString &error)
{
    error.clear();
    if(!m_writable) { error=trHistory("Geçmiş dosyası geçersiz veya desteklenmiyor."); return false; }
    if(!QDir().mkpath(QFileInfo(m_path).absolutePath())) { error=trHistory("Geçmiş kaydedilemedi."); return false; }
    QJsonArray array;
    for(const auto &entry:entries) array.append(entry.toJson());
    const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"entries",array}}).toJson(QJsonDocument::Compact);
    if(bytes.size()>64*1024*1024) { error=trHistory("Geçmiş kaydedilemedi."); return false; }
    QSaveFile file(m_path);
    if(!file.open(QIODevice::WriteOnly)) { error=file.errorString(); return false; }
    if(!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner) ||
       file.write(bytes)!=bytes.size() || !file.commit()) { error=file.errorString(); return false; }
    m_entries=entries; return true;
}

bool ScanHistory::append(const HistoryEntry &entry, QString &error)
{
    if(!HistoryEntry::fromJson(entry.toJson())) { error=trHistory("Geçmiş kaydedilemedi."); return false; }
    auto next=m_entries;
    for(auto it=next.begin();it!=next.end();++it) if(it->id==entry.id) { next.erase(it); break; }
    next.prepend(entry);
    while(next.size()>MaximumEntries) next.removeLast();
    return persist(next,error);
}
bool ScanHistory::remove(const QString &id, QString &error)
{
    auto next=m_entries;
    for(auto it=next.begin();it!=next.end();++it) if(it->id==id) { next.erase(it); break; }
    return persist(next,error);
}
bool ScanHistory::clear(QString &error) { return persist({},error); }

HistoryDiff ScanHistory::compare(const HistoryEntry &older,const HistoryEntry &newer)
{
    QMap<QString,QJsonObject> a,b;
    for(const auto &d:older.devices) a.insert(d.address.toString(),deviceJson(d));
    for(const auto &d:newer.devices) b.insert(d.address.toString(),deviceJson(d));
    HistoryDiff diff;
    for(auto it=b.cbegin();it!=b.cend();++it)
        if(!a.contains(it.key())) diff.added.append(it.key());
        else if(a.value(it.key())!=it.value()) diff.changed.append(it.key());
    for(auto it=a.cbegin();it!=a.cend();++it)
        if(!b.contains(it.key())) diff.missing.append(it.key());
    return diff;
}
