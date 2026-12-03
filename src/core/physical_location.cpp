#include "physical_location.h"
#include "network_map.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>
#include <algorithm>

namespace {
struct Range { QPointF anchor; double distance; };
bool number(const QJsonObject &obj, const char *key, double &value, double min, double max)
{
    const auto entry = obj.value(QLatin1String(key));
    if (!entry.isDouble()) return false;
    value = entry.toDouble();
    return std::isfinite(value) && value >= min && value <= max;
}
std::optional<double> rangeMeters(const QJsonObject &o)
{
    double distance=0;
    if (o.contains("distanceMeters"))
        return number(o,"distanceMeters",distance,0,1000) ? std::optional<double>(distance) : std::nullopt;
    double rssi=0,reference=0,exponent=0;
    if (!number(o,"rssiDbm",rssi,-127,-1) || !number(o,"referenceDbmAt1m",reference,-100,-1)
        || !number(o,"pathLossExponent",exponent,1,6)) return std::nullopt;
    distance=std::pow(10.0,(reference-rssi)/(10.0*exponent));
    return std::isfinite(distance) && distance<=1000 ? std::optional<double>(distance) : std::nullopt;
}
QString macKey(const QString &value)
{
    Device device;
    device.macAddress = value;
    return NetworkSecurityModel::identity(device);
}
std::optional<PhysicalEstimate> solve(const QString &floor, double width, double height,
    const QVector<Range> &ranges)
{
    if (ranges.size() < 3) return std::nullopt;
    const auto &first = ranges.first();
    double xx=0,xy=0,yy=0,xb=0,yb=0;
    for (qsizetype i=1;i<ranges.size();++i) {
        const auto &r=ranges.at(i);
        const double x=2*(r.anchor.x()-first.anchor.x()), y=2*(r.anchor.y()-first.anchor.y());
        const double b=first.distance*first.distance-r.distance*r.distance
            +r.anchor.x()*r.anchor.x()+r.anchor.y()*r.anchor.y()
            -first.anchor.x()*first.anchor.x()-first.anchor.y()*first.anchor.y();
        xx+=x*x; xy+=x*y; yy+=y*y; xb+=x*b; yb+=y*b;
    }
    const double det=xx*yy-xy*xy;
    if (xx<=0 || yy<=0 || det<=0.0025*(xx+yy)*(xx+yy)) return std::nullopt;
    double x=(yy*xb-xy*yb)/det, y=(xx*yb-xy*xb)/det;
    if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    // Refine the algebraic initializer against actual range residuals.
    // Damped Gauss-Newton with backtracking avoids divergent updates.
    const auto cost=[&ranges](double px,double py) {
        double sum=0;
        for (const auto &r:ranges) {
            const double e=std::hypot(px-r.anchor.x(),py-r.anchor.y())-r.distance;
            sum+=e*e;
        }
        return sum;
    };
    for (int iteration=0;iteration<20;++iteration) {
        double a=0.01,b=0,d=0.01,gx=0,gy=0;
        for (const auto &r:ranges) {
            const double dx=x-r.anchor.x(),dy=y-r.anchor.y(),length=std::hypot(dx,dy);
            if (length<1e-6) continue;
            const double jx=dx/length,jy=dy/length,e=length-r.distance;
            a+=jx*jx;b+=jx*jy;d+=jy*jy;gx+=jx*e;gy+=jy*e;
        }
        const double determinant=a*d-b*b;
        if (determinant<=1e-9) break;
        const double sx=(d*gx-b*gy)/determinant,sy=(a*gy-b*gx)/determinant;
        if (std::hypot(sx,sy)<0.0001) break;
        const double oldCost=cost(x,y);
        bool accepted=false;
        for (double step=1.0;step>=0.03125;step*=0.5) {
            const double nx=x-step*sx,ny=y-step*sy;
            if (cost(nx,ny)<oldCost) { x=nx;y=ny;accepted=true;break; }
        }
        if (!accepted) break;
    }
    if (!std::isfinite(x)||!std::isfinite(y)||x<0||x>width||y<0||y>height) return std::nullopt;
    double sum=0;
    for (const auto &r:ranges) {
        const double error=std::hypot(x-r.anchor.x(),y-r.anchor.y())-r.distance;
        sum+=error*error;
    }
    const double residual=std::sqrt(sum/double(ranges.size()));
    if (!std::isfinite(residual)||residual>3.0) return std::nullopt;
    return PhysicalEstimate{floor,{x/width,y/height},residual,int(ranges.size())};
}
}

QMap<QString, PhysicalEstimate> PhysicalLocation::estimates(const QJsonObject &feed,
    const PhysicalMap &layout, const QDateTime &now)
{
    QMap<QString, PhysicalEstimate> result;
    if (feed.value("schema").toInt()!=1 || !now.isValid()) return result;
    const auto time=QDateTime::fromString(feed.value("measuredUtc").toString(),Qt::ISODateWithMs);
    if (!time.isValid() || time.timeSpec()==Qt::LocalTime || time.secsTo(now)<-5 || time.secsTo(now)>30) return result;
    const auto floor=feed.value("floor").toString();
    double width=0,height=0;
    if (!layout.hasFloor(floor)||!number(feed,"widthMeters",width,1,500)
        ||!number(feed,"heightMeters",height,1,500)) return result;
    const auto anchors=feed.value("anchors").toArray(), observations=feed.value("observations").toArray();
    if (anchors.size()>64 || observations.size()>16384) return result;
    QMap<QString,QPointF> positions;
    for (const auto &value:anchors) {
        const auto a=value.toObject(); const auto id=a.value("id").toString();
        double x=0,y=0;
        if (id.isEmpty()||id.size()>100||positions.contains(id)
            ||!number(a,"xMeters",x,0,width)||!number(a,"yMeters",y,0,height)) return {};
        positions.insert(id,{x,y});
    }
    QMap<QString,QMap<QString,Range>> byDevice;
    QSet<QString> invalid;
    for (const auto &value:observations) {
        const auto o=value.toObject(); const auto mac=macKey(o.value("mac").toString());
        const auto anchor=o.value("anchor").toString();
        const auto distance=rangeMeters(o);
        if (mac.isEmpty() || !positions.contains(anchor) || !distance) continue;
        auto &ranges=byDevice[mac];
        if (ranges.contains(anchor)) { invalid.insert(mac); continue; }
        ranges.insert(anchor,{positions.value(anchor),*distance});
    }
    for (auto it=byDevice.cbegin();it!=byDevice.cend();++it) {
        if (invalid.contains(it.key())) continue;
        // Repeated physical anchor coordinates do not add independent evidence.
        QVector<Range> ranges;
        for (const auto &r:it.value()) {
            const bool duplicate=std::any_of(ranges.cbegin(),ranges.cend(),[&r](const Range &other){
                return std::hypot(other.anchor.x()-r.anchor.x(),other.anchor.y()-r.anchor.y())<0.25;
            });
            if (!duplicate) ranges.append(r);
        }
        const auto estimate=solve(floor,width,height,ranges);
        if (estimate) result.insert(it.key(),*estimate);
    }
    return result;
}

QMap<QString,PhysicalSignal> PhysicalLocation::signalEvidence(const QJsonObject &feed,
    const PhysicalMap &layout,const QDateTime &now)
{
    QMap<QString,PhysicalSignal> result;
    const auto time=QDateTime::fromString(feed.value("measuredUtc").toString(),Qt::ISODateWithMs);
    if (feed.value("schema").toInt()!=1 || !layout.hasFloor(feed.value("floor").toString())
        || !now.isValid() || !time.isValid() || time.timeSpec()==Qt::LocalTime
        || time.msecsTo(now)<-5000 || time.msecsTo(now)>30000) return result;
    const auto anchors=feed.value("anchors").toArray(),observations=feed.value("observations").toArray();
    if (anchors.size()>64 || observations.size()>16384) return result;
    QMap<QString,QString> names;
    for (const auto &v:anchors) {
        const auto a=v.toObject();
        const auto id=a.value("id").toString();
        const auto name=a.value("name").toString().trimmed();
        if (id.isEmpty() || id.size()>100 || names.contains(id) || name.size()>100) return {};
        names.insert(id,name.isEmpty()?id:name);
    }
    QMap<QString,QMap<QString,int>> readings;
    for (const auto &v:observations) {
        const auto o=v.toObject();
        const auto mac=macKey(o.value("mac").toString()),anchor=o.value("anchor").toString();
        double dbm=0;
        if (mac.isEmpty() || !names.contains(anchor) || !number(o,"rssiDbm",dbm,-127,-1)) continue;
        auto &perAnchor=readings[mac];
        const int signal=int(std::round(dbm));
        // Keep the weaker reading if repeated in the same batch; duplicates
        // never create another independent reference.
        perAnchor[anchor]=qMin(perAnchor.value(anchor,signal),signal);
    }
    for (auto it=readings.cbegin();it!=readings.cend();++it) {
        PhysicalSignal best; best.dbm=-128;
        for (auto sample=it->cbegin();sample!=it->cend();++sample)
            if (sample.value()>best.dbm) { best.dbm=sample.value();best.anchor=names.value(sample.key()); }
        best.anchors=int(it->size());
        if (best.anchors>0) result.insert(it.key(),best);
    }
    return result;
}

QMap<QString,QVector<PhysicalRangeHint>> PhysicalLocation::rangeHints(const QJsonObject &feed,
    const PhysicalMap &layout,const QDateTime &now)
{
    QMap<QString,QVector<PhysicalRangeHint>> result;
    const auto time=QDateTime::fromString(feed.value("measuredUtc").toString(),Qt::ISODateWithMs);
    const auto floor=feed.value("floor").toString();
    double width=0,height=0;
    if (feed.value("schema").toInt()!=1 || !layout.hasFloor(floor) || !now.isValid()
        || !time.isValid() || time.timeSpec()==Qt::LocalTime || time.msecsTo(now)<-5000 || time.msecsTo(now)>30000
        || !number(feed,"widthMeters",width,1,500) || !number(feed,"heightMeters",height,1,500)) return result;
    const auto anchors=feed.value("anchors").toArray(),observations=feed.value("observations").toArray();
    if (anchors.size()>64 || observations.size()>16384) return result;
    QMap<QString,QPointF> positions;
    for (const auto &v:anchors) {
        const auto a=v.toObject();const auto id=a.value("id").toString();
        double x=0,y=0;
        if (id.isEmpty() || id.size()>100 || positions.contains(id)
            || !number(a,"xMeters",x,0,width) || !number(a,"yMeters",y,0,height)) return {};
        positions.insert(id,{x/width,y/height});
    }
    QMap<QString,QSet<QString>> seen;
    QSet<QString> invalid;
    for (const auto &v:observations) {
        const auto o=v.toObject();const auto mac=macKey(o.value("mac").toString());
        const auto id=o.value("anchor").toString();
        const auto range=rangeMeters(o);
        if (mac.isEmpty() || !positions.contains(id) || !range) continue;
        if (seen[mac].contains(id)) { invalid.insert(mac);continue; }
        seen[mac].insert(id);
        result[mac].append({floor,positions.value(id),{*range/width,*range/height},*range,!o.contains("distanceMeters")});
    }
    for (const auto &mac:invalid) result.remove(mac);
    return result;
}

QMap<QString,int> PhysicalLocation::stationSignals(const QByteArray &output)
{
    static const QRegularExpression station(QStringLiteral("^Station\\s+([0-9a-fA-F:]{17})(?:\\s|$)"));
    static const QRegularExpression signal(QStringLiteral("^\\s*signal:\\s*(-?[0-9]+)(?:\\s|$)"));
    QMap<QString,int> result;
    QString current;
    for (const auto &line:QString::fromUtf8(output).split('\n')) {
        if (line.startsWith(QStringLiteral("Station"))) {
            current=macKey(station.match(line).captured(1));
            continue;
        }
        const auto m=signal.match(line);
        if (current.isEmpty()||!m.hasMatch()) continue;
        bool ok=false; const int value=m.captured(1).toInt(&ok);
        if (ok && value>=-127 && value<0) result.insert(current,qMax(result.value(current,-127),value));
    }
    return result;
}

std::optional<WirelessAssociation> PhysicalLocation::connectedLink(const QByteArray &output)
{
    static const QRegularExpression connected(QStringLiteral("^Connected to ([0-9a-fA-F:]{17})(?:\\s|$)"));
    static const QRegularExpression signal(QStringLiteral("^\\s*signal:\\s*(-?[0-9]+)\\s+dBm"));
    static const QRegularExpression frequency(QStringLiteral("^\\s*freq:\\s*([0-9]+)"));
    WirelessAssociation result;
    for (const auto &line:QString::fromUtf8(output).split('\n')) {
        const auto match=connected.match(line);
        if (match.hasMatch()) result.accessPoint=macKey(match.captured(1));
        const auto s=signal.match(line);
        if (s.hasMatch()) {
            bool ok=false;const int dbm=s.captured(1).toInt(&ok);
            if (ok && dbm>=-127 && dbm<0) result.dbm=dbm;
        }
        const auto f=frequency.match(line);
        if (f.hasMatch()) {
            const int mhz=f.captured(1).toInt();
            if (mhz>=2000 && mhz<=72000) result.frequencyMHz=mhz;
        }
    }
    if (result.accessPoint.isEmpty()) return std::nullopt;
    return result;
}

QMap<QString, WirelessAssociation> PhysicalLocation::routerAssociations(const QByteArray &output)
{
    // Remote collector frames each read with a marker, so multiple JSON objects
    // and ordinary iw output can coexist without guessing JSON boundaries.
    QMap<QString, WirelessAssociation> result;
    const auto merge=[&result](const QString &mac,const WirelessAssociation &candidate) {
        if (mac.isEmpty()) return;
        const auto old=result.constFind(mac);
        if (old==result.cend() || (candidate.dbm && (!old->dbm || *candidate.dbm>*old->dbm)))
            result.insert(mac,candidate);
    };
    static const QRegularExpression header(QStringLiteral("^LEORADAR_(UBUS|IW|IWINFO) ([a-zA-Z0-9_.-]{1,100})$"));
    QString source,iface;
    QByteArray payload;
    const auto flush=[&] {
        if (iface.isEmpty()) return;
        if (source==QStringLiteral("IW")) {
            const auto readings=stationSignals(payload);
            for (auto it=readings.cbegin();it!=readings.cend();++it) merge(it.key(),{iface,it.value(),0});
        } else {
            QJsonParseError error;
            const auto doc=QJsonDocument::fromJson(payload,&error);
            if (error.error!=QJsonParseError::NoError || !doc.isObject()) return;
            const auto obj=doc.object();
            if (source==QStringLiteral("IWINFO")) {
                for (const auto &value:obj.value("results").toArray()) {
                    const auto client=value.toObject();
                    double dbm=0;
                    WirelessAssociation record{iface,std::nullopt,0};
                    if (number(client,"signal",dbm,-127,-1)) record.dbm=int(std::round(dbm));
                    merge(macKey(client.value("mac").toString()),record);
                }
                return;
            }
            const int freq=obj.value("freq").toInt();
            const auto clients=obj.value("clients").toObject();
            for (auto it=clients.begin();it!=clients.end();++it) {
                const auto client=it.value().toObject();
                if (!client.value("assoc").toBool()) continue;
                WirelessAssociation record{iface,std::nullopt,freq>=2000 && freq<=72000?freq:0};
                double dbm=0;
                if (number(client,"signal",dbm,-127,-1)) record.dbm=int(std::round(dbm));
                merge(macKey(it.key()),record);
            }
        }
    };
    for (const auto &line:output.split('\n')) {
        const auto match=header.match(QString::fromUtf8(line).trimmed());
        if (match.hasMatch()) {
            flush();payload.clear();source=match.captured(1);iface=match.captured(2);
        } else if (!iface.isEmpty()) { payload+=line;payload+='\n'; }
    }
    flush();
    return result;
}
