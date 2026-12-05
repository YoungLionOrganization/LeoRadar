#include "live_monitoring_controller.h"
#include <QtTest>

Q_DECLARE_METATYPE(ScanRequest)

class LiveMonitoringControllerTests final : public QObject
{
    Q_OBJECT
private:
    static ScanRequest validRequest()
    {
        ScanRequest request;
        request.network = QHostAddress("192.0.2.0");
        request.prefixLength = 24;
        request.timeoutMs = NetworkScanner::MinimumTimeoutMs;
        return request;
    }
    static ScanReport completeReport()
    {
        ScanReport report;
        report.totalTargets = 10;
        report.completedTargets = 10;
        return report;
    }
private slots:
    void initTestCase() { qRegisterMetaType<ScanRequest>(); }
    void startsWithFrozenConfiguration()
    {
        LiveMonitoringController controller;
        QString error;
        const auto request = validRequest();
        QSignalSpy requested(&controller, &LiveMonitoringController::scanRequested);
        QVERIFY(controller.start(request, 7, false, error));
        QCOMPARE(controller.state(), LiveMonitoringController::State::Starting);
        QCOMPARE(requested.size(), 1);
        QCOMPARE(controller.intervalSeconds(), 7);
        QVERIFY(!controller.recordHistory());
        QVERIFY(controller.isFirstCycle());
        QCOMPARE(controller.completedCycles(), quint64(0));
        QCOMPARE(controller.request().network, request.network);
    }
    void rejectsInvalidConfigurationAndDuplicateStart()
    {
        LiveMonitoringController controller;
        QString error;
        QVERIFY(!controller.start(validRequest(), 0, true, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!controller.isActive());
        QVERIFY(controller.start(validRequest(), 5, true, error));
        QVERIFY(!controller.start(validRequest(), 5, true, error));
        QVERIFY(error.contains(QStringLiteral("zaten etkin")));
    }
    void completedCycleSchedulesNextCycleAndCountsOnlySuccess()
    {
        LiveMonitoringController controller;
        QString error;
        QSignalSpy metrics(&controller, &LiveMonitoringController::sessionMetricsChanged);
        QVERIFY(controller.start(validRequest(), 30, true, error));
        controller.scanStarted();
        controller.scanFinished(completeReport());
        QCOMPARE(controller.state(), LiveMonitoringController::State::Waiting);
        QCOMPARE(controller.completedCycles(), quint64(1));
        QVERIFY(controller.lastCompletedUtc().isValid());
        QCOMPARE(metrics.size(), 2);
        QVERIFY(controller.remainingSeconds() > 0);
        controller.stop();
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopped);
    }
    void incompleteCycleStopsWithoutCounting()
    {
        LiveMonitoringController controller;
        QString error;
        QVERIFY(controller.start(validRequest(), 5, true, error));
        controller.scanStarted();
        ScanReport report;
        report.totalTargets = 10;
        report.completedTargets = 8;
        controller.scanFinished(report);
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopped);
        QCOMPARE(controller.completedCycles(), quint64(0));
    }
    void cancelledCycleStopsWithoutCounting()
    {
        LiveMonitoringController controller;
        QString error;
        QVERIFY(controller.start(validRequest(), 5, true, error));
        controller.scanStarted();
        ScanReport report;
        report.cancelled = true;
        report.totalTargets = 10;
        report.completedTargets = 10;
        controller.scanFinished(report);
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopped);
        QCOMPARE(controller.completedCycles(), quint64(0));
    }
    void stopDuringScanRequestsCancellationAndWaitsForCompletion()
    {
        LiveMonitoringController controller;
        QString error;
        QSignalSpy cancelRequested(&controller, &LiveMonitoringController::cancellationRequested);
        QVERIFY(controller.start(validRequest(), 5, true, error));
        controller.scanStarted();
        controller.stop();
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopping);
        QCOMPARE(cancelRequested.size(), 1);
        ScanReport report;
        report.cancelled = true;
        controller.scanFinished(report);
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopped);
    }
    void failedStartStopsSession()
    {
        LiveMonitoringController controller;
        QString error;
        QVERIFY(controller.start(validRequest(), 5, true, error));
        controller.scanStartFailed();
        QCOMPARE(controller.state(), LiveMonitoringController::State::Stopped);
    }
    void timerRequestsNextCycleOnlyAfterWait()
    {
        LiveMonitoringController controller;
        QString error;
        QSignalSpy requested(&controller, &LiveMonitoringController::scanRequested);
        QVERIFY(controller.start(validRequest(), 1, true, error));
        controller.scanStarted();
        controller.scanFinished(completeReport());
        QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 2, 1800);
        QCOMPARE(controller.state(), LiveMonitoringController::State::Starting);
    }
};
QTEST_GUILESS_MAIN(LiveMonitoringControllerTests)
#include "test_live_monitoring_controller.moc"
