#include "local_service_discovery.h"
#include <QtTest>
class ServiceTests final:public QObject {
    Q_OBJECT
private slots:
    void validatesReplyAndUsesSenderNotLocation() {
        const auto ip=QHostAddress("192.168.1.20");
        const auto d=LocalServiceDiscovery::parseSsdp("HTTP/1.1 200 OK\r\nST: upnp:rootdevice\r\nUSN: uuid:test\r\nLOCATION: http://192.0.2.1/admin\r\n\r\n",ip);
        QVERIFY(d);QVERIFY(d->address==ip);QVERIFY(d->method==DiscoveryMethod::Ssdp);
        QCOMPARE(*d->provider,DiscoveryProvider::Ssdp);
        QVERIFY(d->observedUtc.isValid());
        QVERIFY(!LocalServiceDiscovery::parseSsdp("HTTP/1.1 200 OK\r\n",ip));
    }
    void setupFailureMarksBothMulticastProvidersFailed()
    {
        ScanRequest request;
        request.network=QHostAddress("192.0.2.0");
        request.prefixLength=24;
        request.interfaceIndex=0;
        const auto report=LocalServiceDiscovery::scan(request,[]{return false;});
        QCOMPARE(report.providerStatuses.value(DiscoveryProvider::Mdns).state,
                 DiscoveryProviderState::Failed);
        QCOMPARE(report.providerStatuses.value(DiscoveryProvider::Ssdp).state,
                 DiscoveryProviderState::Failed);
        QVERIFY(!report.error.isEmpty());
    }

    void mdnsRequiresMatchingAddressAndId() {
        QByteArray p=QByteArray::fromHex("12348000000000010000000004686f7374056c6f63616c0000010001000000780004c0a80114");
        const auto d=LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),0x1234);
        QVERIFY(d);QCOMPARE(d->hostname,QStringLiteral("host.local"));
        QCOMPARE(*d->provider,DiscoveryProvider::Mdns);
        QVERIFY(d->observedUtc.isValid());
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.21"),0x1234));
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),1));
        p[12]=char(0xc0);p[13]=char(0x0c);
        QVERIFY(!LocalServiceDiscovery::parseMdns(p,QHostAddress("192.168.1.20"),0x1234));
    }
};
QTEST_APPLESS_MAIN(ServiceTests)
#include "test_local_service_discovery.moc"
