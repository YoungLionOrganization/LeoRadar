#include "scan_controller.h"

#include <QtTest>
#include <QThread>
#include <stdexcept>
#include <atomic>
#include <memory>

class ScanControllerTests final : public QObject
{
    Q_OBJECT

private:
    static ScanRequest validRequest()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs;
        request.interfaceIndex = 0;
        return request;
    }

private slots:
    void rejectsInvalidRequestsBeforeStarting()
    {
        ScanController controller(nullptr, {}, [](QString &) { return true; });
        ScanRequest request = validRequest();
        request.prefixLength = 19;
        QString error;

        QVERIFY(!controller.start(request, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!controller.isRunning());
    }

    void reportsEnvironmentErrors()
    {
        ScanController controller(nullptr, {},
            [](QString &error) {
                error = QStringLiteral("test environment unavailable");
                return false;
            });
        QString error;

        QVERIFY(!controller.start(validRequest(), error));
        QCOMPARE(error, QStringLiteral("test environment unavailable"));
    }

    void convertsEnvironmentValidationExceptionsToErrors()
    {
        ScanController standardExceptionController(
            nullptr, {},
            [](QString &) -> bool {
                throw std::runtime_error("injected environment failure");
            });
        QString error;

        QVERIFY(!standardExceptionController.start(validRequest(), error));
        QVERIFY(error.contains(QStringLiteral("injected environment failure")));
        QVERIFY(!standardExceptionController.isRunning());

        ScanController unknownExceptionController(
            nullptr, {},
            [](QString &) -> bool { throw 42; });
        error.clear();

        QVERIFY(!unknownExceptionController.start(validRequest(), error));
        QVERIFY(error.contains(QStringLiteral("bilinmeyen bir hata")));
        QVERIFY(!unknownExceptionController.isRunning());
    }

    void suppliesErrorWhenEnvironmentCheckFailsSilently()
    {
        ScanController controller(nullptr, {}, [](QString &) { return false; });
        QString error;

        QVERIFY(!controller.start(validRequest(), error));
        QVERIFY(!error.trimmed().isEmpty());
        QVERIFY(!controller.isRunning());
    }

    void forwardsResultsProgressAndCompletion()
    {
        ScanController::ScanFunction fakeScan =
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &,
               const NetworkScanner::ResultCallback &onResult,
               const NetworkScanner::ProgressCallback &onProgress) {
                onResult({"192.0.2.10", "test-host", "Çevrimiçi", 1.5});
                onProgress(2, 4);
                ScanReport report;
                report.cancelled = true; // Avoid the real OS neighbor-cache lookup.
                report.completedTargets = 2;
                report.totalTargets = 4;
                return report;
            };
        ScanController controller(nullptr, fakeScan, [](QString &) { return true; });

        int resultCount = 0;
        int progressCount = 0;
        bool finished = false;
        connect(&controller, &ScanController::resultAvailable, this,
                [&resultCount](const ScanResult &result) {
                    QCOMPARE(result.ip, QStringLiteral("192.0.2.10"));
                    ++resultCount;
                });
        connect(&controller, &ScanController::progressChanged, this,
                [&progressCount](quint32 completed, quint32 total) {
                    QCOMPARE(completed, quint32(2));
                    QCOMPARE(total, quint32(4));
                    ++progressCount;
                });
        connect(&controller, &ScanController::scanFinished, this,
                [&finished](const ScanReport &report) {
                    QCOMPARE(report.completedTargets, quint32(2));
                    QCOMPARE(report.totalTargets, quint32(4));
                    QVERIFY(report.cancelled);
                    finished = true;
                });

        QString error;
        QVERIFY(controller.start(validRequest(), error));
        QTRY_VERIFY(finished);
        QTRY_COMPARE(resultCount, 1);
        QTRY_COMPARE(progressCount, 1);
        QVERIFY(!controller.isRunning());
    }

    void rejectsConcurrentStart()
    {
        ScanController::ScanFunction blockingScan =
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &shouldCancel,
               const NetworkScanner::ResultCallback &,
               const NetworkScanner::ProgressCallback &) {
                while (!shouldCancel())
                    QThread::msleep(1);
                ScanReport report;
                report.cancelled = true;
                return report;
            };
        ScanController controller(nullptr, blockingScan, [](QString &) { return true; });
        QString error;

        QVERIFY(controller.start(validRequest(), error));
        QVERIFY(controller.isRunning());
        QVERIFY(!controller.start(validRequest(), error));
        QVERIFY(error.contains(QStringLiteral("zaten çalışıyor")));
        controller.cancel();
        QTRY_VERIFY(!controller.isRunning());
    }

    void convertsWorkerExceptionsToStructuredErrors()
    {
        ScanController::ScanFunction throwingScan =
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &,
               const NetworkScanner::ResultCallback &,
               const NetworkScanner::ProgressCallback &) -> ScanReport {
                throw std::runtime_error("injected scan failure");
            };
        ScanController controller(nullptr, throwingScan, [](QString &) { return true; });
        bool finished = false;
        QString reportedError;
        connect(&controller, &ScanController::scanFinished, this,
                [&finished, &reportedError](const ScanReport &report) {
                    reportedError = report.error;
                    finished = true;
                });

        QString error;
        QVERIFY(controller.start(validRequest(), error));
        QTRY_VERIFY(finished);
        QVERIFY(reportedError.contains(QStringLiteral("injected scan failure")));
    }

    void destructorCancelsAndWaitsForActiveScan()
    {
        std::atomic_bool scanStarted{false};
        std::atomic_bool cancellationObserved{false};

        ScanController::ScanFunction fakeScan =
            [&scanStarted, &cancellationObserved](
                const ScanRequest &,
                const NetworkScanner::CancelCheck &shouldCancel,
                const NetworkScanner::ResultCallback &,
                const NetworkScanner::ProgressCallback &) {
                scanStarted.store(true, std::memory_order_release);
                while (!shouldCancel())
                    QThread::msleep(1);
                cancellationObserved.store(true, std::memory_order_release);
                ScanReport report;
                report.cancelled = true;
                return report;
            };

        auto controller = std::make_unique<ScanController>(
            nullptr, fakeScan, [](QString &) { return true; });
        QString error;
        QVERIFY(controller->start(validRequest(), error));
        QTRY_VERIFY_WITH_TIMEOUT(scanStarted.load(std::memory_order_acquire), 2000);

        controller.reset();

        QVERIFY(cancellationObserved.load(std::memory_order_acquire));
    }

    void allowsAnotherScanAfterPreviousScanFinishes()
    {
        ScanController controller(
            nullptr,
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &,
               const NetworkScanner::ResultCallback &,
               const NetworkScanner::ProgressCallback &) {
                return ScanReport{};
            },
            [](QString &) { return true; });
        int completedScans = 0;
        connect(&controller, &ScanController::scanFinished, this,
                [&completedScans](const ScanReport &) { ++completedScans; });

        QString error;
        QVERIFY(controller.start(validRequest(), error));
        QTRY_COMPARE_WITH_TIMEOUT(completedScans, 1, 2000);
        QVERIFY(controller.start(validRequest(), error));
        QTRY_COMPARE_WITH_TIMEOUT(completedScans, 2, 2000);
    }

    void localServiceFailureIsReportedPerProvider()
    {
        ScanController::ScanFunction fakeScan =
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &,
               const NetworkScanner::ResultCallback &,
               const NetworkScanner::ProgressCallback &) {
                ScanReport report;
                report.completedTargets=254;
                report.totalTargets=254;
                return report;
            };
        ScanController controller(nullptr,fakeScan,[](QString &){return true;});
        ScanRequest request=validRequest();
        request.readNeighborTable=false;
        request.localServices=true;
        bool finished=false;
        ScanReport completed;
        connect(&controller,&ScanController::scanFinished,this,
                [&finished,&completed](const ScanReport &report){
            completed=report;
            finished=true;
        });
        QString error;
        QVERIFY(controller.start(request,error));
        QTRY_VERIFY_WITH_TIMEOUT(finished,2000);
        QCOMPARE(completed.providerStatuses.value(DiscoveryProvider::Mdns).state,
                 DiscoveryProviderState::Failed);
        QCOMPARE(completed.providerStatuses.value(DiscoveryProvider::Ssdp).state,
                 DiscoveryProviderState::Failed);
        QVERIFY(!completed.neighborError.isEmpty());
    }

    void cancellationReachesRunningScan()
    {
        ScanController::ScanFunction fakeScan =
            [](const ScanRequest &,
               const NetworkScanner::CancelCheck &shouldCancel,
               const NetworkScanner::ResultCallback &,
               const NetworkScanner::ProgressCallback &) {
                while (!shouldCancel())
                    QThread::msleep(1);
                ScanReport report;
                report.cancelled = true;
                return report;
            };
        ScanController controller(nullptr, fakeScan, [](QString &) { return true; });
        bool finished = false;
        connect(&controller, &ScanController::scanFinished, this,
                [&finished](const ScanReport &report) {
                    QVERIFY(report.cancelled);
                    finished = true;
                });

        QString error;
        QVERIFY(controller.start(validRequest(), error));
        controller.cancel();
        QTRY_VERIFY_WITH_TIMEOUT(finished, 2000);
    }
};

QTEST_GUILESS_MAIN(ScanControllerTests)
#include "test_scan_controller.moc"
