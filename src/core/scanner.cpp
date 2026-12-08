#include "scanner.h"
#include <QCoreApplication>
#include "icmp_probe.h"
#include "active_arp_probe.h"
#include "network_interface_discovery.h"
#include <QNetworkInterface>
#include <QSet>

#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QThreadPool>
#include <QRunnable>

#include <algorithm>
#include <atomic>
#include <exception>
#include <utility>

namespace {

using ProbeOutcome = NetworkScanner::ProbeOutcome;
using ProbeResult = NetworkScanner::ProbeResult;

quint32 maskForPrefix(int prefix)
{
    if (prefix <= 0 || prefix > 32)
        return 0;

    return 0xFFFFFFFFu << (32 - prefix);
}
}

QString discoveryProviderName(DiscoveryProvider provider)
{
    switch (provider) {
    case DiscoveryProvider::Icmp: return QCoreApplication::translate("LeoRadar", "ICMP");
    case DiscoveryProvider::ActiveArp: return QCoreApplication::translate("LeoRadar", "Etkin ARP");
    case DiscoveryProvider::NeighborCache: return QCoreApplication::translate("LeoRadar", "Komşu önbelleği");
    case DiscoveryProvider::Mdns: return QCoreApplication::translate("LeoRadar", "mDNS");
    case DiscoveryProvider::Ssdp: return QCoreApplication::translate("LeoRadar", "SSDP");
    case DiscoveryProvider::ReverseDns: return QCoreApplication::translate("LeoRadar", "Reverse DNS");
    case DiscoveryProvider::TcpConnect: return QCoreApplication::translate("LeoRadar", "TCP bağlantısı");
    case DiscoveryProvider::Udp: return QCoreApplication::translate("LeoRadar", "UDP");
    }
    return QCoreApplication::translate("LeoRadar", "Bilinmeyen sağlayıcı");
}

QString discoveryProviderStateName(DiscoveryProviderState state)
{
    switch (state) {
    case DiscoveryProviderState::NotRequested: return QCoreApplication::translate("LeoRadar", "İstenmedi");
    case DiscoveryProviderState::Completed: return QCoreApplication::translate("LeoRadar", "Tamamlandı");
    case DiscoveryProviderState::Degraded: return QCoreApplication::translate("LeoRadar", "Kısmi");
    case DiscoveryProviderState::Failed: return QCoreApplication::translate("LeoRadar", "Başarısız");
    case DiscoveryProviderState::NotRun: return QCoreApplication::translate("LeoRadar", "Çalıştırılmadı");
    case DiscoveryProviderState::Cancelled: return QCoreApplication::translate("LeoRadar", "İptal edildi");
    }
    return QCoreApplication::translate("LeoRadar", "Bilinmiyor");
}

bool NetworkScanner::validateRequest(const ScanRequest &request, QString &error)
{
    error.clear();

    if (request.network.protocol() != QAbstractSocket::IPv4Protocol
        || request.network.isNull() || request.network.isLoopback()
        || request.network.isMulticast() || request.network == QHostAddress::AnyIPv4
        || request.network == QHostAddress::Broadcast) {
        error = QCoreApplication::translate("LeoRadar", "Geçerli bir IPv4 hedef ağı belirtilmelidir.");
        return false;
    }

    if (request.prefixLength < 20 || request.prefixLength > 30) {
        error = QCoreApplication::translate("LeoRadar", "Desteklenen ağ maskesi /20 ile /30 arasındadır.");
        return false;
    }

    if (request.interfaceIndex < 0) {
        error = QCoreApplication::translate("LeoRadar", "Ağ arayüzü indeksi negatif olamaz.");
        return false;
    }

    if (request.concurrency < MinimumConcurrency || request.concurrency > MaximumConcurrency) {
        error = QCoreApplication::translate("LeoRadar", "Eşzamanlı işçi sayısı 1–32 arasında olmalıdır.");
        return false;
    }

    if (request.timeoutMs < MinimumTimeoutMs || request.timeoutMs > MaximumTimeoutMs) {
        error = QString(QCoreApplication::translate("LeoRadar", "Zaman aşımı %1–%2 ms arasında olmalıdır."))
                    .arg(MinimumTimeoutMs)
                    .arg(MaximumTimeoutMs);
        return false;
    }

    return true;
}

bool NetworkScanner::validateEnvironment(QString &error, const QStringList &searchPaths)
{
    error.clear();
#if defined(Q_OS_WIN)
    Q_UNUSED(searchPaths);
    // Windows uses the native IP Helper ICMP API and does not require ping.exe.
    return true;
#else
    if (QStandardPaths::findExecutable("ping", searchPaths).isEmpty()) {
#ifdef Q_OS_LINUX
        error = QCoreApplication::translate("LeoRadar", "ping komutu bulunamadı. iputils paketini kurun.");
#elif defined(Q_OS_WIN)
        error = QCoreApplication::translate("LeoRadar", "Windows ping aracı bulunamadı. Sistem PATH ayarını kontrol edin.");
#elif defined(Q_OS_MACOS)
        error = QCoreApplication::translate("LeoRadar", "macOS ping aracı bulunamadı. Sistem PATH ayarını kontrol edin.");
#else
        error = QCoreApplication::translate("LeoRadar", "Bu platformda ping komutu bulunamadı.");
#endif
        return false;
    }
    return true;
#endif
}

bool NetworkScanner::parseCidr(const QString &cidr, ScanRequest &request, QString &error)
{
    error.clear();
    const QStringList parts = cidr.trimmed().split('/');
    if (parts.size() != 2 || parts.at(0).trimmed().isEmpty()
        || parts.at(1).trimmed().isEmpty()) {
        error = QCoreApplication::translate("LeoRadar", "CIDR biçimi geçersiz. Örnek: 192.168.1.0/24");
        return false;
    }

    QHostAddress address;
    bool prefixOk = false;
    const int prefix = parts.at(1).trimmed().toInt(&prefixOk);
    if (!address.setAddress(parts.at(0).trimmed())
        || address.protocol() != QAbstractSocket::IPv4Protocol
        || address.isLoopback() || address.isMulticast()
        || address == QHostAddress::AnyIPv4 || address == QHostAddress::Broadcast
        || !prefixOk || prefix < 20 || prefix > 30) {
        error = QCoreApplication::translate("LeoRadar", "Tek noktaya yayın yapan bir IPv4 CIDR kullanın; desteklenen maske /20 ile /30 arasındadır.");
        return false;
    }

    const quint32 mask = maskForPrefix(prefix);
    const quint32 network = address.toIPv4Address() & mask;

    // Commit parsed values only after every validation succeeds.
    request.network = QHostAddress(network);
    request.prefixLength = prefix;
    return true;
}

ScanReport NetworkScanner::scan(const ScanRequest &request,
                                const CancelCheck &shouldCancel,
                                const ResultCallback &onResult,
                                const ProbeFunction &probe,
                                const ProgressCallback &onProgress)
{
    ScanReport report;
    if (!validateRequest(request, report.error))
        return report;

    const quint32 network = request.network.toIPv4Address();
    const quint32 mask = maskForPrefix(request.prefixLength);
    const quint32 first = (network & mask) + 1;
    const quint32 last = (network | ~mask) - 1;
    const quint32 totalTargets = last - first + 1;
    report.totalTargets = totalTargets;

    const auto cancelled = [&shouldCancel] {
        if (!shouldCancel)
            return false;
        try {
            return shouldCancel();
        } catch (...) {
            return true;
        }
    };
    if (cancelled()) {
        report.cancelled = true;
        return report;
    }

    IcmpInterfaceBinding icmpBinding;
    if (!probe && request.enforceIcmpBinding) {
        const QNetworkInterface interface =
            QNetworkInterface::interfaceFromIndex(request.icmpInterfaceIndex);
        bool sourceStillAssigned = false;
        if (interface.isValid()) {
            for (const QNetworkAddressEntry &entry : interface.addressEntries()) {
                if (entry.ip() == request.icmpSourceAddress) {
                    sourceStillAssigned = true;
                    break;
                }
            }
        }
        if (!interface.isValid()
            || !interface.flags().testFlag(QNetworkInterface::IsUp)
            || !interface.flags().testFlag(QNetworkInterface::IsRunning)
            || interface.name() != request.icmpInterfaceName
            || !sourceStillAssigned) {
            report.error = QCoreApplication::translate(
                "LeoRadar", "Canlı izleme için sabitlenen ağ rotası artık kullanılamıyor.");
            return report;
        }
        icmpBinding.interfaceIndex = request.icmpInterfaceIndex;
        icmpBinding.interfaceName = request.icmpInterfaceName;
        icmpBinding.sourceAddress = request.icmpSourceAddress;
    } else if (!probe && !NetworkInterfaceDiscovery::resolveIcmpBinding(
                             request.interfaceIndex, request.network, request.prefixLength,
                             icmpBinding, report.error)) {
        return report;
    }

    if (!probe && !validateEnvironment(report.error))
        return report;

    const QString pingExecutable = probe ? QString() : QStandardPaths::findExecutable("ping");

    QMutex resultMutex;
    QMutex progressMutex;
    QVector<ScanResult> found;
    QVector<DeviceObservation> arpFound;
    QString arpError;
    std::atomic_bool arpDisabled{false};
    QSet<quint32> localIps;
    if (request.activeArp && !probe) {
        const auto iface=QNetworkInterface::interfaceFromIndex(request.interfaceIndex);
        bool sameSubnet=false;
        for (const auto &entry:iface.addressEntries()) {
            if (entry.ip().protocol()!=QAbstractSocket::IPv4Protocol) continue;
            localIps.insert(entry.ip().toIPv4Address());
            if (entry.prefixLength()==request.prefixLength && entry.ip().isInSubnet(request.network,request.prefixLength)) sameSubnet=true;
        }
        if (!sameSubnet) {
            arpDisabled.store(true);
            arpError=QCoreApplication::translate("LeoRadar","Aktif ARP yalnızca seçili yerel ağda kullanılabilir.");
        }
    }
    QString firstError;
    quint32 lastReportedProgress = 0;
    std::atomic_bool abortForError{false};
    std::atomic_bool probeCancelled{false};
    std::atomic<quint32> nextAddress{first};
    std::atomic<quint32> completedTargets{0};
    QThreadPool pool;
    pool.setMaxThreadCount(request.concurrency);

    const quint32 progressInterval = qMax<quint32>(1u, totalTargets / 100u);
    const auto shouldStop = [&] {
        return cancelled() || abortForError.load(std::memory_order_relaxed)
            || probeCancelled.load(std::memory_order_relaxed);
    };
    const auto reportProgress = [&](quint32 completed) {
        if (!onProgress
            || (completed % progressInterval != 0 && completed != totalTargets))
            return;

        QMutexLocker lock(&progressMutex);
        if (completed <= lastReportedProgress)
            return;
        lastReportedProgress = completed;
        try {
            onProgress(completed, totalTargets);
        } catch (...) {
            // Progress callback failures must not escape a worker thread.
        }
    };

    // Keep only a fixed number of workers alive; do not enqueue thousands of per-host tasks.
    const int workerCount = qMin(request.concurrency, static_cast<int>(totalTargets));
    for (int worker = 0; worker < workerCount; ++worker) {
        pool.start(QRunnable::create([&] {
            while (!shouldStop()) {
                const quint32 value = nextAddress.fetch_add(1, std::memory_order_relaxed);
                if (value > last)
                    return;

                const QString ip = QHostAddress(value).toString();
                ProbeResult probeResult;
                try {
                    probeResult = probe
                        ? probe(ip, request.timeoutMs, shouldStop)
                        : IcmpProbe::run(pingExecutable, ip, request.timeoutMs, shouldStop,
                                        icmpBinding.interfaceName, icmpBinding.sourceAddress);
                } catch (const std::exception &exception) {
                    probeResult = {ProbeOutcome::Failed,
                                   QString(QCoreApplication::translate("LeoRadar", "Keşif sağlayıcısı hata verdi: %1"))
                                       .arg(QString::fromUtf8(exception.what()))};
                } catch (...) {
                    probeResult = {ProbeOutcome::Failed,
                                   QCoreApplication::translate("LeoRadar", "Keşif sağlayıcısı bilinmeyen bir hata verdi.")};
                }

                if (probeResult.outcome == ProbeOutcome::Cancelled) {
                    probeCancelled.store(true, std::memory_order_relaxed);
                    return;
                }

                // Optional ARP is a second probe only for nonresponding hosts.
                // A permission or platform failure disables ARP, not ICMP.
                if (request.activeArp && !probe && !arpDisabled.load() && !localIps.contains(value)
                    && probeResult.outcome==ProbeOutcome::NoResponse && !shouldStop()) {
                    const auto arp=ActiveArpProbe::run(request,ip,qMin(request.timeoutMs,500),shouldStop);
                    if (arp.outcome==ArpProbeResult::Outcome::Cancelled) {
                        probeCancelled.store(true);return;
                    }
                    if (arp.observation) {
                        QMutexLocker lock(&resultMutex);
                        arpFound.append(*arp.observation);
                    } else if (arp.outcome==ArpProbeResult::Outcome::Failed) {
                        QMutexLocker lock(&resultMutex);
                        if (arpError.isEmpty()) arpError=arp.error;
                        arpDisabled.store(true);
                    }
                }
                const quint32 completed =
                    completedTargets.fetch_add(1, std::memory_order_relaxed) + 1;
                reportProgress(completed);

                if (probeResult.outcome == ProbeOutcome::Failed) {
                    {
                        QMutexLocker lock(&resultMutex);
                        if (firstError.isEmpty())
                            firstError = probeResult.error.isEmpty()
                                ? QCoreApplication::translate("LeoRadar", "Keşif sağlayıcısı başarısız oldu.")
                                : probeResult.error;
                    }
                    abortForError.store(true, std::memory_order_relaxed);
                    return;
                }

                if (probeResult.outcome != ProbeOutcome::Reachable || shouldStop())
                    continue;

                const ScanResult result{ip, {}, "Çevrimiçi", probeResult.latencyMs,
                                        QDateTime::currentDateTimeUtc()};
                {
                    QMutexLocker lock(&resultMutex);
                    found.append(result);
                }

                // This callback runs concurrently on worker threads; UI callers must queue updates.
                if (onResult) {
                    try {
                        onResult(result);
                    } catch (...) {
                        // Callback failures must not escape a worker thread.
                    }
                }
            }
        }));
    }

    pool.waitForDone();
    report.completedTargets = completedTargets.load(std::memory_order_relaxed);
    std::sort(found.begin(), found.end(), [](const ScanResult &left, const ScanResult &right) {
        return QHostAddress(left.ip).toIPv4Address()
            < QHostAddress(right.ip).toIPv4Address();
    });
    report.results = std::move(found);
    report.neighborObservations=std::move(arpFound);
    report.neighborError=std::move(arpError);
    report.error = std::move(firstError);
    report.cancelled = report.error.isEmpty()
        && (cancelled() || probeCancelled.load(std::memory_order_relaxed));

    DiscoveryProviderStatus icmpStatus;
    icmpStatus.state = report.cancelled ? DiscoveryProviderState::Cancelled
        : !report.error.isEmpty() ? DiscoveryProviderState::Failed
        : report.completedTargets == report.totalTargets
            ? DiscoveryProviderState::Completed : DiscoveryProviderState::Degraded;
    icmpStatus.observationCount = static_cast<quint32>(report.results.size());
    for (const ScanResult &result : report.results) {
        if (result.observedUtc.isValid()
            && (!icmpStatus.lastObservationUtc.isValid()
                || result.observedUtc > icmpStatus.lastObservationUtc))
            icmpStatus.lastObservationUtc = result.observedUtc;
    }
    icmpStatus.completedUtc = QDateTime::currentDateTimeUtc();
    icmpStatus.error = report.error;
    report.providerStatuses.insert(DiscoveryProvider::Icmp, icmpStatus);

    DiscoveryProviderStatus arpStatus;
    if (!request.activeArp) {
        arpStatus.state = DiscoveryProviderState::NotRequested;
    } else if (probe) {
        arpStatus.state = DiscoveryProviderState::NotRun;
        arpStatus.error = QCoreApplication::translate(
            "LeoRadar", "Etkin ARP sağlayıcısı enjekte edilmiş ICMP testinde çalıştırılmadı.");
    } else if (report.cancelled) {
        arpStatus.state = DiscoveryProviderState::Cancelled;
    } else if (arpError.isEmpty()) {
        arpStatus.state = DiscoveryProviderState::Completed;
    } else {
        arpStatus.state = arpFound.isEmpty()
            ? DiscoveryProviderState::Failed : DiscoveryProviderState::Degraded;
        arpStatus.error = arpError;
    }
    arpStatus.observationCount = static_cast<quint32>(report.neighborObservations.size());
    for (const DeviceObservation &observation : report.neighborObservations) {
        if (observation.observedUtc.isValid()
            && (!arpStatus.lastObservationUtc.isValid()
                || observation.observedUtc > arpStatus.lastObservationUtc))
            arpStatus.lastObservationUtc = observation.observedUtc;
    }
    arpStatus.completedUtc = QDateTime::currentDateTimeUtc();
    report.providerStatuses.insert(DiscoveryProvider::ActiveArp, arpStatus);
    return report;
}
