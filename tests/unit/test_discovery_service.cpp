#include "discovery_service.h"

#include <QtTest>

#include <QPointer>
#include <QVector>

#include <utility>

class DiscoveryServiceTests final : public QObject
{
    Q_OBJECT

private:
    struct PendingLookup
    {
        QString ip;
        DiscoveryService::Completion completion;
    };

    static DiscoveryService::Resolver makeResolver(
        QVector<PendingLookup> &pending, int &nextId)
    {
        return [&pending, &nextId](const QString &ip, const QObject *context,
                                   DiscoveryService::Completion completion) {
            QPointer<QObject> guard(const_cast<QObject *>(context));
            auto guardedCompletion =
                [guard, completion = std::move(completion)](const QString &hostname,
                                                            bool succeeded) {
                    if (guard)
                        completion(hostname, succeeded);
                };
            pending.push_back({ip, std::move(guardedCompletion)});
            return nextId++;
        };
    }

private slots:
    void boundsConcurrentLookupsAndDrainsQueue()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        service.beginGeneration(1);

        for (int i = 1; i <= 12; ++i)
            service.requestReverseLookup(QStringLiteral("192.0.2.%1").arg(i), 1);

        QCOMPARE(pending.size(), DiscoveryService::MaxConcurrentReverseLookups);
        for (int i = 0; i < 12; ++i) {
            const auto completion = pending.at(i).completion;
            completion(QStringLiteral("host-%1.example").arg(i + 1), true);
        }
        QCOMPARE(pending.size(), 12);
        QCOMPARE(pending.last().ip, QStringLiteral("192.0.2.12"));
    }

    void exposesPendingLookupCountAndSignalsGenerationDrain()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        QSignalSpy drained(&service, &DiscoveryService::generationLookupsFinished);
        service.beginGeneration(13);

        for (int i = 1; i <= 3; ++i)
            service.requestReverseLookup(QStringLiteral("192.0.2.%1").arg(i), 13);

        QCOMPARE(service.pendingLookupCount(), 3);
        pending.at(0).completion(QStringLiteral("one.example"), true);
        QCOMPARE(service.pendingLookupCount(), 2);
        QCOMPARE(drained.size(), 0);

        pending.at(1).completion(QStringLiteral(""), false);
        QCOMPARE(service.pendingLookupCount(), 1);
        QCOMPARE(drained.size(), 0);

        pending.at(2).completion(QStringLiteral("three.example"), true);
        QCOMPARE(service.pendingLookupCount(), 0);
        QCOMPARE(drained.size(), 1);
        QCOMPARE(drained.constFirst().constFirst().toULongLong(), quint64(13));
    }

    void resolverStartFailureStillDrainsGeneration()
    {
        DiscoveryService service(nullptr,
            [](const QString &, QObject *, DiscoveryService::Completion) { return -1; },
            [](int) {});
        QSignalSpy drained(&service, &DiscoveryService::generationLookupsFinished);
        service.beginGeneration(14);
        service.requestReverseLookup(QStringLiteral("192.0.2.14"), 14);

        QCOMPARE(service.pendingLookupCount(), 0);
        QCOMPARE(drained.size(), 1);
        QCOMPARE(drained.constFirst().constFirst().toULongLong(), quint64(14));
    }

    void deduplicatesRequestsWithinGeneration()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        service.beginGeneration(7);

        service.requestReverseLookup(QStringLiteral("192.0.2.10"), 7);
        service.requestReverseLookup(QStringLiteral("192.0.2.10"), 7);

        QCOMPARE(pending.size(), 1);
    }

    void abortsOldGenerationAndIgnoresLateCompletion()
    {
        QVector<PendingLookup> pending;
        QVector<int> aborted;
        int nextId = 40;
        DiscoveryService service(nullptr, makeResolver(pending, nextId),
                                 [&aborted](int id) { aborted.push_back(id); });
        QSignalSpy resolved(&service, &DiscoveryService::hostnameResolved);

        service.beginGeneration(1);
        service.requestReverseLookup(QStringLiteral("192.0.2.20"), 1);
        QCOMPARE(pending.size(), 1);

        const auto oldCompletion = pending.first().completion;
        QSignalSpy drained(&service, &DiscoveryService::generationLookupsFinished);
        service.beginGeneration(2);

        QCOMPARE(aborted, QVector<int>{40});
        oldCompletion(QStringLiteral("stale.example"), true);
        QCOMPARE(resolved.size(), 0);
        QCOMPARE(drained.size(), 0);
        QCOMPARE(service.pendingLookupCount(), 0);

        service.requestReverseLookup(QStringLiteral("192.0.2.21"), 1);
        QCOMPARE(pending.size(), 1);
        service.requestReverseLookup(QStringLiteral("192.0.2.21"), 2);
        QCOMPARE(pending.size(), 2);
        QCOMPARE(service.pendingLookupCount(), 1);
        pending.last().completion(QStringLiteral("current.example"), true);
        QCOMPARE(drained.size(), 1);
        QCOMPARE(drained.constFirst().constFirst().toULongLong(), quint64(2));
    }

    void emitsOnlySuccessfulUsefulHostnames()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        QSignalSpy resolved(&service, &DiscoveryService::hostnameResolved);
        service.beginGeneration(3);

        service.requestReverseLookup(QStringLiteral("192.0.2.30"), 3);
        pending.at(0).completion(QStringLiteral("192.0.2.30"), true);
        QCOMPARE(resolved.size(), 0);

        service.requestReverseLookup(QStringLiteral("192.0.2.31"), 3);
        pending.at(1).completion(QStringLiteral(""), false);
        QCOMPARE(resolved.size(), 0);

        service.requestReverseLookup(QStringLiteral("192.0.2.32"), 3);
        pending.at(2).completion(QStringLiteral("  workstation.example  "), true);
        QCOMPARE(resolved.size(), 1);
        QCOMPARE(resolved.at(0).at(0).toString(), QStringLiteral("192.0.2.32"));
        QCOMPARE(resolved.at(0).at(1).toString(), QStringLiteral("workstation.example"));
    }

    void capsQueuedRequests()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        service.beginGeneration(11);

        const int requestLimit = DiscoveryService::MaxConcurrentReverseLookups
            + DiscoveryService::MaxQueuedReverseLookups;
        for (int i = 0; i < requestLimit + 1; ++i) {
            const int second = 1 + ((i >> 16) & 0xff);
            const int third = (i >> 8) & 0xff;
            const int fourth = i & 0xff;
            service.requestReverseLookup(
                QStringLiteral("10.%1.%2.%3").arg(second).arg(third).arg(fourth), 11);
        }

        QCOMPARE(pending.size(), DiscoveryService::MaxConcurrentReverseLookups);
        for (int i = 0; i < requestLimit; ++i) {
            const auto completion = pending.at(i).completion;
            completion(QStringLiteral("node-%1.example").arg(i), true);
        }
        QCOMPARE(pending.size(), requestLimit);
    }

    void abortsActiveLookupsOnDestruction()
    {
        QVector<PendingLookup> pending;
        QVector<int> aborted;
        int nextId = 70;
        {
            auto *service = new DiscoveryService(
                nullptr, makeResolver(pending, nextId),
                [&aborted](int id) { aborted.push_back(id); });
            service->beginGeneration(12);
            service->requestReverseLookup(QStringLiteral("192.0.2.50"), 12);
            service->requestReverseLookup(QStringLiteral("192.0.2.51"), 12);
            const auto lateCompletion = pending.first().completion;
            delete service;
            lateCompletion(QStringLiteral("late.example"), true);
        }

        QCOMPARE(aborted.size(), 2);
        QVERIFY(aborted.contains(70));
        QVERIFY(aborted.contains(71));
    }

    void rejectsInvalidAndStaleRequests()
    {
        QVector<PendingLookup> pending;
        int nextId = 1;
        DiscoveryService service(nullptr, makeResolver(pending, nextId), [](int) {});
        service.beginGeneration(9);

        service.requestReverseLookup(QStringLiteral("not-an-ip"), 9);
        service.requestReverseLookup(QStringLiteral("127.0.0.1"), 9);
        service.requestReverseLookup(QStringLiteral("224.0.0.1"), 9);
        service.requestReverseLookup(QStringLiteral("192.0.2.40"), 8);

        QCOMPARE(pending.size(), 0);
    }
};

QTEST_GUILESS_MAIN(DiscoveryServiceTests)
#include "test_discovery_service.moc"
