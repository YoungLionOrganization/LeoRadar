#include "local_service_discovery.h"
#include <QtTest>
class ServiceTests final:public QObject {
    Q_OBJECT
private slots:
    void validatesReplyAndUsesSenderNotLocation() {
        const auto ip=QHostAddress("192.168.1.20");
        const auto d=LocalServiceDiscovery::parseSsdp("HTTP/1.1 200 OK\r\nST: upnp:rootdevice\r\nUSN: uuid:test\r\nLOCATION: http://192.0.2.1/admin\r\n\r\n",ip);
        QVERIFY(d);QVERIFY(d->address==ip);QVERIFY(d->method==DiscoveryMethod::Ssdp);
        QVERIFY(!LocalServiceDiscovery::parseSsdp("HTTP/1.1 200 OK\r\n",ip));
    }
    void mdnsRequiresMatchingAddressAndId() {
        QByteArray p=QByteArray::fromHex("12348000000000010000000004686f7374056c6f63616c0000010001000000780004c0a80114");
        const auto d=LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),0x1234);
        QVERIFY(d);QCOMPARE(d->hostname,QStringLiteral("host.local"));
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.21"),0x1234));
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),1));
        p[12]=char(0xc0);p[13]=char(0x0c);
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),0x1234));
    }
};
QTEST_APPLESS_MAIN(ServiceTests)
#include "test_local_service_discovery.moc"
