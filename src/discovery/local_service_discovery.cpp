#include "local_service_discovery.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QNetworkInterface>
#include <QNetworkDatagram>
#include <QUdpSocket>
#include <QRandomGenerator>
#include <QSet>
#include <QVariant>
#include <QStringList>

namespace {
quint16 word(const QByteArray &b,qsizetype p) {
    return (quint16(quint8(b.at(p)))<<8)|quint8(b.at(p+1));
}
void appendWord(QByteArray &b,quint16 w) { b.append(char(w>>8));b.append(char(w&255)); }
bool usable(const QHostAddress &sender) {
    return sender.protocol()==QAbstractSocket::IPv4Protocol&&!sender.isNull()&&!sender.isLoopback()
        &&!sender.isMulticast()&&sender!=QHostAddress::AnyIPv4&&sender!=QHostAddress::Broadcast;
}
// Bounded compressed DNS name reader; never follow a pointer twice.
bool name(const QByteArray &b,qsizetype &offset,QString &value) {
    qsizetype p=offset;
    bool jumped=false;
    QSet<qsizetype> visited;
    QStringList labels;
    int length=0;
    for (int i=0;i<128;++i) {
        if (p<0||p>=b.size()||visited.contains(p)) return false;
        visited.insert(p);
        const int n=quint8(b.at(p++));
        if (n==0) {
            if (!jumped) offset=p;
            value=labels.join('.');
            return true;
        }
        if ((n&0xc0)==0xc0) {
            if (p>=b.size()) return false;
            const qsizetype target=((n&0x3f)<<8)|quint8(b.at(p++));
            if (target>=p-2) return false;
            if (!jumped) {offset=p;jumped=true;}
            p=target;continue;
        }
        if (n>63||p+n>b.size()||length+n+1>253) return false;
        const auto label=b.mid(p,n);
        for (char ch:label) if (quint8(ch)<32 || ch=='.' || quint8(ch)==127) return false;
        labels.append(QString::fromUtf8(label));length+=n+1;p+=n;
    }
    return false;
}
QByteArray query(quint16 id,const QByteArray &type) {
    QByteArray b;
    appendWord(b,id);appendWord(b,0);appendWord(b,1);appendWord(b,0);appendWord(b,0);appendWord(b,0);
    for (const auto &label:type.split('.')) { b.append(char(label.size()));b+=label; }
    b.append(char(0));appendWord(b,12);appendWord(b,1);return b;
}
}

std::optional<DeviceObservation> LocalServiceDiscovery::parseSsdp(const QByteArray &packet,const QHostAddress &sender)
{
    if (!usable(sender)||packet.size()>8192||packet.contains(char(0))) return std::nullopt;
    const auto lines=packet.split('\n');
    if (lines.isEmpty()||!lines.first().trimmed().startsWith("HTTP/1.1 200 ")) return std::nullopt;
    QByteArray st,usn;
    for (const auto &line:lines) {
        const auto colon=line.indexOf(':');
        if (colon<1) continue;
        const auto key=line.left(colon).trimmed().toLower(),value=line.mid(colon+1).trimmed();
        if (key=="st") st=value;
        else if (key=="usn") usn=value;
    }
    if (st.isEmpty()||usn.isEmpty()||st.size()>512||usn.size()>512) return std::nullopt;
    DeviceObservation d;d.address=sender;d.method=DiscoveryMethod::Ssdp;d.reachable=true;
    // Never fetch LOCATION URLs or assert manufacturer from an HTTP server header.
    return d;
}

std::optional<DeviceObservation> LocalServiceDiscovery::parseMdns(const QByteArray &packet,const QHostAddress &sender,quint16 queryId)
{
    if (!usable(sender)||packet.size()<12||packet.size()>16384||word(packet,0)!=queryId
        ||(word(packet,2)&0x800f)!=0x8000) return std::nullopt;
    const int questions=word(packet,4),records=int(word(packet,6))+word(packet,8)+word(packet,10);
    if (questions>32||records>256) return std::nullopt;
    qsizetype p=12;QString label;
    for (int i=0;i<questions;++i) {
        if (!name(packet,p,label)||p+4>packet.size()) return std::nullopt;
        p+=4;
    }
    QString host;
    for (int i=0;i<records;++i) {
        if (!name(packet,p,label)||p+10>packet.size()) return std::nullopt;
        const auto type=word(packet,p),klass=word(packet,p+2),len=word(packet,p+8);
        p+=10;
        if (p+len>packet.size()) return std::nullopt;
        if (type==1&&(klass&0x7fff)==1&&len==4&&label.endsWith(QStringLiteral(".local"),Qt::CaseInsensitive)) {
            quint32 ip=0;
            for (int n=0;n<4;++n) ip=(ip<<8)|quint8(packet.at(p+n));
            // A service advertisement may proxy another host. Match only the responder.
            if (ip==sender.toIPv4Address()) {
                if (!host.isEmpty()&&host.compare(label,Qt::CaseInsensitive)!=0) return std::nullopt;
                host=label;
            }
        }
        p+=len;
    }
    if (host.isEmpty()) return std::nullopt;
    DeviceObservation d;d.address=sender;d.method=DiscoveryMethod::Mdns;d.hostname=host;d.reachable=true;
    return d;
}

LocalServiceReport LocalServiceDiscovery::scan(const ScanRequest &request,const NetworkScanner::CancelCheck &cancel)
{
    LocalServiceReport report;
    const auto tr=[](const char *s){return QCoreApplication::translate("LeoRadar",s);};
    QString error;
    if (!NetworkScanner::validateRequest(request,error)) {report.error=error;return report;}
    const auto iface=QNetworkInterface::interfaceFromIndex(request.interfaceIndex);
    QHostAddress source;
    for (const auto &entry:iface.addressEntries())
        if (entry.ip().protocol()==QAbstractSocket::IPv4Protocol&&entry.prefixLength()==request.prefixLength
            &&entry.ip().isInSubnet(request.network,request.prefixLength)) {source=entry.ip();break;}
    if (source.isNull()||!iface.flags().testFlag(QNetworkInterface::IsUp)) {
        report.error=tr("Yerel servis keşfi seçili yerel ağ gerektirir.");return report;
    }
    if (cancel&&cancel()) {report.cancelled=true;return report;}
    QUdpSocket socket;
    if (!socket.bind(source,0)) {report.error=socket.errorString();return report;}
    socket.setMulticastInterface(iface);
    socket.setSocketOption(QAbstractSocket::MulticastTtlOption,1);
    const QByteArray ssdp="M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: ssdp:all\r\n\r\n";
    bool sent=socket.writeDatagram(ssdp,QHostAddress("239.255.255.250"),1900)>=0;
    QSet<quint16> ids;
    for (const auto &type:{"_workstation._tcp.local","_http._tcp.local","_ipp._tcp.local","_airplay._tcp.local","_googlecast._tcp.local","_smb._tcp.local"}) {
        quint16 id;
        do {id=quint16(QRandomGenerator::global()->bounded(1,65536));} while(ids.contains(id));
        ids.insert(id);
        if (socket.writeDatagram(query(id,QByteArray(type)),QHostAddress("224.0.0.251"),5353)>=0) sent=true;
    }
    if (!sent) {report.error=socket.errorString();return report;}
    QElapsedTimer timer;timer.start();
    QSet<QString> seen;
    const quint32 mask=0xffffffffu<<(32-request.prefixLength);
    const quint32 network=request.network.toIPv4Address()&mask;
    int processed=0;
    while (timer.elapsed()<1800 && processed<8192) {
        if (cancel&&cancel()) {report.cancelled=true;break;}
        if (!socket.hasPendingDatagrams()) socket.waitForReadyRead(50);
        while (socket.hasPendingDatagrams()&&processed++<8192) {
            if (cancel&&cancel()) {report.cancelled=true;return report;}
            const auto packet=socket.receiveDatagram(16384);
            const auto sender=packet.senderAddress();
            if (!usable(sender)||!sender.isInSubnet(request.network,request.prefixLength)
                ||sender.toIPv4Address()==network||sender.toIPv4Address()==(network|~mask)) continue;
            std::optional<DeviceObservation> observed;
            const auto data=packet.data();
            if (packet.senderPort()==5353&&data.size()>=12&&ids.contains(word(data,0)))
                observed=parseMdns(data,sender,word(data,0));
            else observed=parseSsdp(data,sender);
            if (!observed) continue;
            const auto key=sender.toString()+QLatin1Char('/')+QString::number(int(observed->method));
            if (seen.contains(key)) continue;
            seen.insert(key);report.observations.append(*observed);
        }
    }
    return report;
}
