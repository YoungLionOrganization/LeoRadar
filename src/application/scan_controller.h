#pragma once

#include "scanner.h"

#include <QObject>
#include <QFutureWatcher>

#include <atomic>
#include <functional>

class ScanController final : public QObject
{
    Q_OBJECT

public:
    using ScanFunction = std::function<ScanReport(
        const ScanRequest &,
        const NetworkScanner::CancelCheck &,
        const NetworkScanner::ResultCallback &,
        const NetworkScanner::ProgressCallback &)>;

    using EnvironmentCheck = std::function<bool(QString &error)>;

    explicit ScanController(QObject *parent = nullptr,
                            ScanFunction scanFunction = {},
                            EnvironmentCheck environmentCheck = {});
    ~ScanController() override;

    bool start(const ScanRequest &request, QString &error);
    void cancel();
    bool isRunning() const;

signals:
    void resultAvailable(const ScanResult &result);
    void progressChanged(quint32 completed, quint32 total);
    void scanFinished(const ScanReport &report);

private:
    QFutureWatcher<ScanReport> *m_watcher{};
    ScanFunction m_scanFunction;
    EnvironmentCheck m_environmentCheck;
    std::atomic_bool m_cancelRequested{false};
    quint64 m_generation{0};
};
