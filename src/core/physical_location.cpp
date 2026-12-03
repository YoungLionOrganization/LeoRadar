#include "physical_location.h"
#include "network_map.h"
#include <QJsonArray>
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
    const double x=(yy*xb-xy*yb)/det, y=(xx*yb-xy*xb)/det;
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
        const auto anchor=o.value("anchor").toString(); double distance=0;
        if (mac.isEmpty() || !positions.contains(anchor)) continue;
        if (o.contains("distanceMeters")) {
            if (!number(o,"distanceMeters",distance,0,1000)) continue;
        } else {
            // RSSI ranging is optional and requires explicit per-link calibration.
            // A single generic transmit-power assumption is not a distance measurement.
            double rssi=0, reference=0, exponent=0;
            if (!number(o,"rssiDbm",rssi,-127,-1)
                || !number(o,"referenceDbmAt1m",reference,-100,-1)
                || !number(o,"pathLossExponent",exponent,1,6)) continue;
            distance=std::pow(10.0,(reference-rssi)/(10.0*exponent));
            if (!std::isfinite(distance) || distance>1000) continue;
        }
        auto &ranges=byDevice[mac];
        if (ranges.contains(anchor)) { invalid.insert(mac); continue; }
        ranges.insert(anchor,{positions.value(anchor),distance});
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
        if (ok && value>=-127 && value<0) result.insert(current,value);
    }
    return result;
}
