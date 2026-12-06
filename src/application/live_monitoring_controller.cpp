#include "live_monitoring_controller.h"

LiveMonitoringController::LiveMonitoringController(QObject *parent)
    : QObject(parent)
{
    m_intervalTimer.setSingleShot(true);
    m_countdownTimer.setInterval(1000);
    connect(&m_intervalTimer, &QTimer::timeout, this, [this] {
        if (m_state != State::Waiting) return;
        m_countdownTimer.stop();
        setState(State::Starting);
        emit scanRequested(m_request);
    });
    connect(&m_countdownTimer, &QTimer::timeout, this, [this] {
        if (m_state == State::Waiting) emit countdownChanged(remainingSeconds());
    });
}

bool LiveMonitoringController::start(const ScanRequest &request, int intervalSeconds,
                                      bool recordHistory, QString &error)
{
    error.clear();
    if (isActive()) {
        error = tr("Canlı izleme zaten etkin.");
        return false;
    }
    if (intervalSeconds < 1 || intervalSeconds > 300) {
        error = tr("Canlı izleme aralığı 1 ile 300 saniye arasında olmalıdır.");
        return false;
    }
    if (!NetworkScanner::validateRequest(request, error)) return false;

    m_request = request;
    m_intervalSeconds = intervalSeconds;
    m_recordHistory = recordHistory;
    m_firstCycle = true;
    m_completedCycles = 0;
    m_lastCompletedUtc = {};
    stopTimers();
    setState(State::Starting);
    emit sessionMetricsChanged(m_completedCycles, m_lastCompletedUtc);
    emit scanRequested(m_request);
    return true;
}

void LiveMonitoringController::stop()
{
    if (!isActive()) return;
    stopTimers();
    if (m_state == State::Scanning) {
        setState(State::Stopping);
        emit cancellationRequested();
    } else {
        setState(State::Stopped);
    }
}

void LiveMonitoringController::scanStarted()
{
    if (m_state != State::Starting) return;
    m_countdownTimer.stop();
    setState(State::Scanning);
}

void LiveMonitoringController::scanFinished(const ScanReport &report)
{
    if (m_state != State::Scanning && m_state != State::Stopping) return;
    const bool wasStopping = m_state == State::Stopping;
    const bool complete = !wasStopping && !report.cancelled && report.error.isEmpty()
        && report.totalTargets > 0 && report.completedTargets == report.totalTargets;
    if (complete) {
        ++m_completedCycles;
        m_lastCompletedUtc = QDateTime::currentDateTimeUtc();
        emit sessionMetricsChanged(m_completedCycles, m_lastCompletedUtc);
    }
    if (wasStopping || report.cancelled || !report.error.isEmpty()
        || report.totalTargets == 0 || report.completedTargets != report.totalTargets) {
        stopTimers();
        setState(State::Stopped);
        return;
    }
    m_intervalTimer.start(m_intervalSeconds * 1000);
    m_countdownTimer.start();
    setState(State::Waiting);
    if (m_state == State::Waiting)
        emit countdownChanged(remainingSeconds());
}

void LiveMonitoringController::scanStartFailed()
{
    if (!isActive()) return;
    stopTimers();
    setState(State::Stopped);
}

int LiveMonitoringController::remainingSeconds() const
{
    if (m_state != State::Waiting || !m_intervalTimer.isActive()) return 0;
    return qMax(0, (m_intervalTimer.remainingTime() + 999) / 1000);
}

void LiveMonitoringController::setState(State state)
{
    if (m_state == state) return;
    m_state = state;
    emit stateChanged(m_state);
}

void LiveMonitoringController::stopTimers()
{
    m_intervalTimer.stop();
    m_countdownTimer.stop();
}
