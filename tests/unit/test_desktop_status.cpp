#include "desktop_status.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

class DesktopStatusTests final: public QObject {
    Q_OBJECT
private slots:
    void aggregatesOnlyAndProtectsOwner() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        DesktopStatus first(dir.path()), second(dir.path());
        Device online;online.address=QHostAddress("192.168.1.2");online.hostname="private-host";
        online.reachability=DeviceReachability::Reachable;online.latencyMs=4;
        Device missed;missed.notObservedInLatestScan=true;missed.latencyMs=100;
        QVERIFY(first.publish({online,missed,Device{}},true,false,3,{},5));
        QVERIFY(!second.publish({},false,false,0,{},-1));
        QFile file(dir.filePath("leoradar-widget-v1.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes=file.readAll();file.close();
        const auto json=QJsonDocument::fromJson(bytes).object();
        QCOMPARE(json.value("devices").toInt(),3);
        QCOMPARE(json.value("reachable").toInt(),1);
        QCOMPARE(json.value("missed").toInt(),1);
        QCOMPARE(json.value("unknown").toInt(),1);
        QCOMPARE(json.value("averageLatencyMs").toDouble(),4.0);
        QVERIFY(!bytes.contains("192.168.1.2"));QVERIFY(!bytes.contains("private-host"));
        second.clear();QVERIFY(file.exists());
        first.clear();QVERIFY(!file.exists());
        QVERIFY(second.publish({},false,false,0,{},-1));
    }
};
QTEST_GUILESS_MAIN(DesktopStatusTests)
#include "test_desktop_status.moc"
