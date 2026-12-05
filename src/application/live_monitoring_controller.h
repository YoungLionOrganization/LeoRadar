#pragma once

#include "scanner.h"

#include <QObject>
#include <QDateTime>
#include <QTimer>

class LiveMonitoringController final : public QObject
{
    Q_OBJECT

public:
    enum class State { Stopped, Starting, Scanning, Waiting, Stopping };
    Q_ENUM(State)

    explicit LiveMonitoringController(QObject *parent = nullptr);

    bool start(const ScanRequest &request, int intervalSeconds, bool recordHistory, QString &error);
    void stop();
    void scanStarted();
    void scanFinished(const ScanReport &report);
    void scanStartFailed();

    State state() const { return m_state; }
    bool isActive() const { return m_state != State::Stopped; }
    bool isScanning() const { return m_state == State::Scanning || m_state == State::Stopping; }
    bool recordHistory() const { return m_recordHistory; }
    bool isFirstCycle() const { return m_firstCycle; }
    void markFirstCycleStarted() { m_firstCycle = false; }
    int intervalSeconds() const { return m_intervalSeconds; }
    int remainingSeconds() const;
    quint64 completedCycles() const { return m_completedCycles; }
    QDateTime lastCompletedUtc() const { return m_lastCompletedUtc; }
    const ScanRequest &request() const { return m_request; }

signals:
    void scanRequested(const ScanRequest &request);
    void cancellationRequested();
    void stateChanged(LiveMonitoringController::State state);
    void countdownChanged(int remainingSeconds);
    void sessionMetricsChanged(quint64 completedCycles, const QDateTime &lastCompletedUtc);

private:
    void setState(State state);
    void stopTimers();

    QTimer m_intervalTimer;
    QTimer m_countdownTimer;
    ScanRequest m_request;
    State m_state{State::Stopped};
    int m_intervalSeconds{5};
    bool m_recordHistory{true};
    bool m_firstCycle{false};
    quint64 m_completedCycles{0};
    QDateTime m_lastCompletedUtc;
};
