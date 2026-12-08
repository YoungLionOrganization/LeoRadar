#include "scan_history.h"
#include "discovery_service.h"
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class ScanHistoryTests final : public QObject {
    Q_OBJECT
private:
    static HistoryEntry entry(const QString &id) {
        HistoryEntry e;
        e.id=id; e.startedUtc=QDateTime::currentDateTimeUtc();
        e.target="192.168.1.0/24"; e.request.network=QHostAddress("192.168.1.0");
        e.durationMs=1234; e.report.totalTargets=254; e.report.completedTargets=100;
        e.report.cancelled=true;
        Device d; d.address=QHostAddress("192.168.1.2"); d.hostname="nas";
        d.latencyMs=2.5; d.reachability=DeviceReachability::Reachable;
        d.discoveryMethods={DiscoveryMethod::Icmp};
        d.providerLastObservedUtc.insert(DiscoveryProvider::Icmp,e.startedUtc);
        e.devices.append(d);
        DiscoveryProviderStatus icmp;
        icmp.state=DiscoveryProviderState::Completed;
        icmp.observationCount=1;
        icmp.lastObservationUtc=e.startedUtc;
        icmp.completedUtc=e.startedUtc;
        e.report.providerStatuses.insert(DiscoveryProvider::Icmp,icmp);
        return e;
    }
private slots:
    void roundTripAndDeletion() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path=dir.filePath("history.json");
        QString error;
        ScanHistory first(path); QVERIFY(first.load(error));
        QVERIFY2(first.append(entry("a"),error),qPrintable(error));
        QVERIFY2(first.append(entry("b"),error),qPrintable(error));
        ScanHistory second(path); QVERIFY2(second.load(error),qPrintable(error));
        QCOMPARE(second.entries().size(),2);
        QCOMPARE(second.entries().first().id,QStringLiteral("b"));
        QCOMPARE(second.entries().first().devices.first().hostname,QStringLiteral("nas"));
        QCOMPARE(second.entries().first().devices.first().providerLastObservedUtc.value(
                     DiscoveryProvider::Icmp),second.entries().first().startedUtc);
        QCOMPARE(second.entries().first().report.providerStatuses.value(
                     DiscoveryProvider::Icmp).state,DiscoveryProviderState::Completed);
        QVERIFY(second.entries().first().report.cancelled);
        QVERIFY(second.remove("b",error));
        QVERIFY(second.clear(error));
        ScanHistory third(path); QVERIFY(third.load(error)); QVERIFY(third.entries().isEmpty());
    }
    void recordsPendingDnsEnrichmentAndKeepsLegacyRecordsReadable()
    {
        auto withPending = entry("dns-pending");
        withPending.request.resolveHostnames = true;
        withPending.pendingDnsLookupsAtSave = 3;
        const auto restored = HistoryEntry::fromJson(withPending.toJson());
        QVERIFY(restored.has_value());
        QVERIFY(restored->pendingDnsLookupsAtSave.has_value());
        QCOMPARE(*restored->pendingDnsLookupsAtSave, 3);

        auto legacy = entry("legacy");
        auto legacyJson = legacy.toJson();
        legacyJson.insert("dns", true);
        const auto restoredLegacy = HistoryEntry::fromJson(legacyJson);
        QVERIFY(restoredLegacy.has_value());
        QVERIFY(!restoredLegacy->pendingDnsLookupsAtSave.has_value());
    }

    void delayedResolverPendingCountIsFrozenInHistorySnapshot()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("history.json");
        QVector<DiscoveryService::Completion> completions;
        int nextId = 1;
        DiscoveryService service(
            nullptr,
            [&completions, &nextId](const QString &, QObject *,
                                    DiscoveryService::Completion completion) {
                completions.append(std::move(completion));
                return nextId++;
            },
            [](int) {});
        QSignalSpy resolved(&service, &DiscoveryService::hostnameResolved);
        service.beginGeneration(31);
        service.requestReverseLookup("192.0.2.1", 31);
        service.requestReverseLookup("192.0.2.2", 31);
        QCOMPARE(service.pendingLookupCount(), 2);
        QCOMPARE(completions.size(), 2);

        HistoryEntry snapshot = entry("delayed-dns");
        snapshot.request.resolveHostnames = true;
        snapshot.pendingDnsLookupsAtSave = service.pendingLookupCount();
        QString error;
        ScanHistory history(path);
        QVERIFY(history.load(error));
        QVERIFY2(history.append(snapshot, error), qPrintable(error));

        completions.at(0)("resolved-one.example", true);
        QCOMPARE(service.pendingLookupCount(), 1);
        QCOMPARE(resolved.size(), 1);

        ScanHistory afterFirstCompletion(path);
        QVERIFY(afterFirstCompletion.load(error));
        QCOMPARE(afterFirstCompletion.entries().first().pendingDnsLookupsAtSave.value(), 2);
        QCOMPARE(afterFirstCompletion.entries().first().devices.first().hostname,
                 QStringLiteral("nas"));

        // A new scan generation cancels the old request. Its delayed callback
        // cannot publish into the new generation or rewrite the saved snapshot.
        service.beginGeneration(32);
        completions.at(1)("late-two.example", true);
        QCOMPARE(resolved.size(), 1);
        ScanHistory afterGenerationChange(path);
        QVERIFY(afterGenerationChange.load(error));
        QCOMPARE(afterGenerationChange.entries().first().pendingDnsLookupsAtSave.value(), 2);
        QCOMPARE(afterGenerationChange.entries().first().devices.first().hostname,
                 QStringLiteral("nas"));
    }

    void providerTimestampsDoNotPolluteHistoryComparisons()
    {
        auto older=entry("provider-old");
        auto newer=entry("provider-new");
        newer.devices.first().providerLastObservedUtc[DiscoveryProvider::Icmp]
            =older.startedUtc.addSecs(10);
        QCOMPARE(ScanHistory::compare(older,newer).changed.size(),0);
    }

    void rejectsInvalidPendingDnsCounts()
    {
        auto value = entry("invalid-pending");
        value.request.resolveHostnames = true;
        auto object = value.toJson();
        object.insert("pendingDnsLookupsAtSave", -1);
        QVERIFY(!HistoryEntry::fromJson(object));

        object.insert("pendingDnsLookupsAtSave", 4105);
        QVERIFY(!HistoryEntry::fromJson(object));

        value.request.resolveHostnames = false;
        object = value.toJson();
        object.insert("pendingDnsLookupsAtSave", 1);
        QVERIFY(!HistoryEntry::fromJson(object));
    }

    void corruptFileIsNotOverwritten() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path=dir.filePath("history.json");
        QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("invalid"); file.close();
        QString error; ScanHistory h(path); QVERIFY(!h.load(error));
        QVERIFY(!h.append(entry("a"),error));
        QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),QByteArray("invalid"));
    }
    void comparesObservationsByIp() {
        auto a=entry("a"), b=entry("b");
        b.devices.first().hostname="changed";
        Device d; d.address=QHostAddress("192.168.1.3"); b.devices.append(d);
        auto diff=ScanHistory::compare(a,b);
        QCOMPARE(diff.added,QStringList({"192.168.1.3"}));
        QCOMPARE(diff.changed,QStringList({"192.168.1.2"}));
        QVERIFY(diff.missing.isEmpty());
        diff=ScanHistory::compare(b,a);
        QCOMPARE(diff.missing,QStringList({"192.168.1.3"}));
    }
    void retainsMostRecent50() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); ScanHistory h(dir.filePath("history.json"));
        QString error;
        for(int i=0;i<52;++i) QVERIFY2(h.append(entry(QString::number(i)),error),qPrintable(error));
        QCOMPARE(h.entries().size(),50);
        QCOMPARE(h.entries().first().id,QStringLiteral("51"));
        QCOMPARE(h.entries().last().id,QStringLiteral("2"));
    }
};
QTEST_APPLESS_MAIN(ScanHistoryTests)
#include "test_scan_history.moc"
