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
            DiscoveryProviderStatus neighborStatus;
            if (!request.readNeighborTable) {
                neighborStatus.state=DiscoveryProviderState::NotRequested;
            } else if (report.cancelled) {
                neighborStatus.state=DiscoveryProviderState::Cancelled;
            } else if (!report.error.isEmpty()) {
                neighborStatus.state=DiscoveryProviderState::NotRun;
                neighborStatus.error=report.error;
            } else {
                const NeighborTableReport neighbors = NeighborTableReader::read(request);
                report.neighborObservations += neighbors.observations;
                neighborStatus.observationCount=static_cast<quint32>(neighbors.observations.size());
                for (const DeviceObservation &observation : neighbors.observations) {
                    if (observation.observedUtc.isValid()
                        && (!neighborStatus.lastObservationUtc.isValid()
                            || observation.observedUtc>neighborStatus.lastObservationUtc))
                        neighborStatus.lastObservationUtc=observation.observedUtc;
                }
                if (neighbors.error.isEmpty()) {
                    neighborStatus.state=DiscoveryProviderState::Completed;
                } else {
                    neighborStatus.state=neighbors.observations.isEmpty()
                        ? DiscoveryProviderState::Failed : DiscoveryProviderState::Degraded;
                    neighborStatus.error=neighbors.error;
                    if (!report.neighborError.isEmpty())
                        report.neighborError+=QStringLiteral(" · ");
                    report.neighborError+=neighbors.error;
                }
            }
            neighborStatus.completedUtc=QDateTime::currentDateTimeUtc();
            report.providerStatuses.insert(DiscoveryProvider::NeighborCache,neighborStatus);

            if (!request.localServices) {
                DiscoveryProviderStatus notRequested;
                notRequested.state=DiscoveryProviderState::NotRequested;
                notRequested.completedUtc=QDateTime::currentDateTimeUtc();
                report.providerStatuses.insert(DiscoveryProvider::Mdns,notRequested);
                report.providerStatuses.insert(DiscoveryProvider::Ssdp,notRequested);
            } else if (report.cancelled) {
                DiscoveryProviderStatus cancelled;
                cancelled.state=DiscoveryProviderState::Cancelled;
                cancelled.completedUtc=QDateTime::currentDateTimeUtc();
                report.providerStatuses.insert(DiscoveryProvider::Mdns,cancelled);
                report.providerStatuses.insert(DiscoveryProvider::Ssdp,cancelled);
            } else if (!report.error.isEmpty()) {
                DiscoveryProviderStatus notRun;
                notRun.state=DiscoveryProviderState::NotRun;
                notRun.error=report.error;
                notRun.completedUtc=QDateTime::currentDateTimeUtc();
                report.providerStatuses.insert(DiscoveryProvider::Mdns,notRun);
                report.providerStatuses.insert(DiscoveryProvider::Ssdp,notRun);
            } else {
                const auto services=LocalServiceDiscovery::scan(request,shouldCancel);
                report.neighborObservations+=services.observations;
                report.cancelled=services.cancelled;
                for (auto it=services.providerStatuses.cbegin();
                     it!=services.providerStatuses.cend();++it)
                    report.providerStatuses.insert(it.key(),it.value());
                if (!services.error.isEmpty()) {
                    if (!report.neighborError.isEmpty())
                        report.neighborError+=QStringLiteral(" · ");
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
