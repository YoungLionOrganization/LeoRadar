#include "scanner.h"

#include <QtTest>
#include <QTemporaryDir>
#include <QThread>

#include <atomic>
#include <thread>

class ScannerTests final : public QObject
{
    Q_OBJECT

private slots:
    void parsesAndNormalizesIpv4Cidr()
    {
        ScanRequest request;
        QString error = "stale error";

        QVERIFY2(NetworkScanner::parseCidr("192.168.1.37/24", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("192.168.1.0"));
        QCOMPARE(request.prefixLength, 24);
        QVERIFY(error.isEmpty());
    }

    void acceptsLargestSupportedNetwork()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("10.0.0.1/20", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("10.0.0.0"));
        QCOMPARE(request.prefixLength, 20);
    }

    void acceptsSmallestSupportedNetwork()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("192.168.1.2/30", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("192.168.1.0"));
        QCOMPARE(request.prefixLength, 30);
    }

    void rejectsMalformedCidr()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1", request, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/24/extra", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/", request, error));
        QVERIFY(!NetworkScanner::parseCidr("/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/not-a-prefix", request, error));
    }

    void rejectsIpv6()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("2001:db8::1/64", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsUnsupportedPrefixes()
    {
        ScanRequest request;
        QString error;

        for (const QString &cidr : {
                 "192.168.1.1/0", "192.168.1.1/19", "192.168.1.1/31",
                 "192.168.1.1/32", "192.168.1.1/33", "192.168.1.1/-1"
             }) {
            QVERIFY2(!NetworkScanner::parseCidr(cidr, request, error),
                     qPrintable(cidr));
            QVERIFY(!error.isEmpty());
        }
    }

    void rejectsInvalidIpv4Address()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("999.168.1.1/24", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsNonUnicastTargets()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("0.0.0.0/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("127.0.0.1/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("224.0.0.1/24", request, error));
        QVERIFY(!NetworkScanner::parseCidr("255.255.255.255/24", request, error));
    }

    void parsingFailureDoesNotMutateRequest()
    {
        ScanRequest request;
        request.network = QHostAddress("10.20.30.0");
        request.prefixLength = 24;
        request.timeoutMs = 2500;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("invalid/24", request, error));
        QCOMPARE(request.network.toString(), QString("10.20.30.0"));
        QCOMPARE(request.prefixLength, 24);
        QCOMPARE(request.timeoutMs, 2500);
    }

    void validatesScanRequestBoundaries()
    {
        ScanRequest request;
        request.network = QHostAddress("192.168.1.0");
        QString error;

        request.prefixLength = 20;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs;
        QVERIFY2(NetworkScanner::validateRequest(request, error), qPrintable(error));

        request.prefixLength = 30;
        request.timeoutMs = NetworkScanner::MaximumTimeoutMs;
        QVERIFY2(NetworkScanner::validateRequest(request, error), qPrintable(error));

        request.prefixLength = 19;
        QVERIFY(!NetworkScanner::validateRequest(request, error));
        QVERIFY(!error.isEmpty());

        request.prefixLength = 31;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.prefixLength = 24;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs - 1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.timeoutMs = NetworkScanner::MaximumTimeoutMs + 1;
        QVERIFY(!NetworkScanner::validateRequest(request, error));

        request.timeoutMs = 1000;
        request.network = QHostAddress("2001:db8::1");
        QVERIFY(!NetworkScanner::validateRequest(request, error));
    }

    void rejectsReservedScanNetworks()
    {
        ScanRequest request;
        QString error;
        request.prefixLength = 24;

        for (const QHostAddress &address : {
                 QHostAddress(QHostAddress::AnyIPv4),
                 QHostAddress("127.0.0.0"),
                 QHostAddress("224.0.0.0"),
                 QHostAddress(QHostAddress::Broadcast)
             }) {
            request.network = address;
            QVERIFY2(!NetworkScanner::validateRequest(request, error),
                     qPrintable(address.toString()));
            QVERIFY(!error.isEmpty());
        }
    }

    void reportsMissingPingDependency()
    {
        QTemporaryDir emptySearchPath;
        QVERIFY(emptySearchPath.isValid());

        QString error;
        QVERIFY(!NetworkScanner::validateEnvironment(error, {emptySearchPath.path()}));
        QVERIFY(!error.isEmpty());
    }

    void scanRejectsInvalidRequestsWithoutProbing()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 31;

        const ScanReport report = NetworkScanner::scan(request, [] { return false; });
        QVERIFY(report.results.isEmpty());
        QVERIFY(!report.error.isEmpty());
        QVERIFY(!report.cancelled);
    }

    void scanHonorsCancellationBeforeScheduling()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        bool callbackInvoked = false;
        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return true; },
            [&callbackInvoked](const ScanResult &) { callbackInvoked = true; });

        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.isEmpty());
        QVERIFY(report.cancelled);
        QVERIFY(!callbackInvoked);
    }

    void scanUsesInjectedProbeAndReturnsStableResults()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 29;

        std::atomic_int probeCalls{0};
        std::atomic_int resultCallbacks{0};
        std::atomic_int observedTimeout{-1};
        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return false; },
            [&resultCallbacks](const ScanResult &) {
                resultCallbacks.fetch_add(1, std::memory_order_relaxed);
            },
            [&probeCalls, &observedTimeout](const QString &ip, int timeoutMs,
                                                const NetworkScanner::CancelCheck &) {
                probeCalls.fetch_add(1, std::memory_order_relaxed);
                observedTimeout.store(timeoutMs, std::memory_order_relaxed);
                if (ip.endsWith(".1"))
                    QThread::msleep(30);
                else if (ip.endsWith(".2"))
                    QThread::msleep(15);
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Reachable, {}};
            });

        QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
        QVERIFY(!report.cancelled);
        QCOMPARE(probeCalls.load(), 6);
        QCOMPARE(resultCallbacks.load(), 6);
        QCOMPARE(observedTimeout.load(), 1000);
        QCOMPARE(report.results.size(), 6);
        for (int index = 0; index < report.results.size(); ++index) {
            QCOMPARE(report.results.at(index).ip,
                     QString("192.0.2.%1").arg(index + 1));
        }
    }

    void scanReportsInjectedProbeFailures()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        const ScanReport report = NetworkScanner::scan(
            request,
            [] { return false; },
            {},
            [](const QString &, int, const NetworkScanner::CancelCheck &) {
                return NetworkScanner::ProbeResult{
                    NetworkScanner::ProbeOutcome::Failed, "controlled probe failure"};
            });

        QVERIFY(report.results.isEmpty());
        QCOMPARE(report.error, QString("controlled probe failure"));
        QVERIFY(!report.cancelled);
    }

    void scanCancelsDuringActiveInjectedProbe()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 30;

        std::atomic_bool cancel{false};
        std::atomic_bool probeStarted{false};
        ScanReport report;
        std::thread scanThread([&] {
            report = NetworkScanner::scan(
                request,
                [&cancel] { return cancel.load(std::memory_order_relaxed); },
                {},
                [&probeStarted](const QString &, int,
                                const NetworkScanner::CancelCheck &shouldStop) {
                    probeStarted.store(true, std::memory_order_relaxed);
                    while (!shouldStop())
                        QThread::msleep(1);
                    return NetworkScanner::ProbeResult{
                        NetworkScanner::ProbeOutcome::Cancelled, {}};
                });
        });

        for (int attempt = 0; attempt < 1000
             && !probeStarted.load(std::memory_order_relaxed); ++attempt) {
            QThread::msleep(1);
        }
        const bool started = probeStarted.load(std::memory_order_relaxed);
        cancel.store(true, std::memory_order_relaxed);
        scanThread.join();

        QVERIFY(started);
        QVERIFY(report.results.isEmpty());
        QVERIFY(report.error.isEmpty());
        QVERIFY(report.cancelled);
    }
};

QTEST_GUILESS_MAIN(ScannerTests)

#include "test_scanner.moc"
