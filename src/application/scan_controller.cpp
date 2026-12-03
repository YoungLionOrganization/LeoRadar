#include "scan_controller.h"

#include "neighbor_table.h"
#include "local_service_discovery.h"

#include <QMetaObject>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>
#include <utility>

ScanController::ScanController(QObject *parent, ScanFunction scanFunction,
                               EnvironmentCheck environmentCheck)
    : QObject(parent),
      m_watcher(new QFutureWatcher<ScanReport>(this)),
      m_scanFunction(std::move(scanFunction)),
      m_environmentCheck(std::move(environmentCheck))
{
    if (!m_environmentCheck) {
        m_environmentCheck = [](QString &error) {
            return NetworkScanner::validateEnvironment(error);
        };
    }

    if (!m_scanFunction) {
        m_scanFunction = [](const ScanRequest &request,
                            const NetworkScanner::CancelCheck &shouldCancel,
                            const NetworkScanner::ResultCallback &onResult,
                            const NetworkScanner::ProgressCallback &onProgress) {
            return NetworkScanner::scan(request, shouldCancel, onResult, {}, onProgress);
        };
    }

    connect(m_watcher, &QFutureWatcher<ScanReport>::finished, this, [this] {
        emit scanFinished(m_watcher->result());
    });
}

ScanController::~ScanController()
{
    cancel();
    if (m_watcher->isRunning())
        m_watcher->waitForFinished();
}

bool ScanController::start(const ScanRequest &request, QString &error)
{
    error.clear();
    if (isRunning()) {
        error = tr("Başka bir tarama zaten çalışıyor.");
        return false;
    }
    if (!NetworkScanner::validateRequest(request, error))
        return false;

    bool environmentReady = false;
    try {
        environmentReady = m_environmentCheck(error);
    } catch (const std::exception &exception) {
        error = tr("Tarama ortamı doğrulanırken beklenmeyen hata: %1")
                    .arg(QString::fromLocal8Bit(exception.what()));
        return false;
    } catch (...) {
        error = tr("Tarama ortamı doğrulanırken bilinmeyen bir hata oluştu.");
        return false;
    }

    if (!environmentReady) {
        if (error.trimmed().isEmpty())
            error = tr("Tarama ortamı kullanıma hazır değil.");
        return false;
    }

    m_cancelRequested.store(false);
    const quint64 generation = ++m_generation;

    m_watcher->setFuture(QtConcurrent::run([this, request, generation] {
        ScanReport report;
        const NetworkScanner::CancelCheck shouldCancel = [this] {
            return m_cancelRequested.load();
        };
        const NetworkScanner::ResultCallback onResult =
            [this, generation](const ScanResult &result) {
                QMetaObject::invokeMethod(this, [this, generation, result] {
                    if (generation == m_generation)
                        emit resultAvailable(result);
                }, Qt::QueuedConnection);
            };
        const NetworkScanner::ProgressCallback onProgress =
            [this, generation](quint32 completed, quint32 total) {
                QMetaObject::invokeMethod(this, [this, generation, completed, total] {
                    if (generation == m_generation)
                        emit progressChanged(completed, total);
                }, Qt::QueuedConnection);
            };

        try {
            report = m_scanFunction(request, shouldCancel, onResult, onProgress);
            if (request.readNeighborTable && !report.cancelled && report.error.isEmpty()) {
                const NeighborTableReport neighbors = NeighborTableReader::read(request);
                report.neighborObservations += neighbors.observations;
                if (!neighbors.error.isEmpty()) {
                    if (!report.neighborError.isEmpty()) report.neighborError+=QStringLiteral(" · ");
                    report.neighborError+=neighbors.error;
                }
            }
            if (request.localServices && !report.cancelled && report.error.isEmpty()) {
                const auto services=LocalServiceDiscovery::scan(request,shouldCancel);
                report.neighborObservations+=services.observations;
                report.cancelled=services.cancelled;
                if (!services.error.isEmpty()) {
                    if (!report.neighborError.isEmpty()) report.neighborError+=QStringLiteral(" · ");
                    report.neighborError+=services.error;
                }
            }
        } catch (const std::exception &exception) {
            report.error = tr("Tarama sırasında beklenmeyen hata: %1")
                               .arg(QString::fromLocal8Bit(exception.what()));
        } catch (...) {
            report.error = tr("Tarama sırasında bilinmeyen bir hata oluştu.");
        }
        return report;
    }));
    return true;
}

void ScanController::cancel()
{
    m_cancelRequested.store(true);
}

bool ScanController::isRunning() const
{
    return m_watcher->isRunning();
}
