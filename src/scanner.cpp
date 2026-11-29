#include "scanner.h"

#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QRunnable>

#include <algorithm>
#include <atomic>
#include <exception>
#include <utility>

namespace {
constexpr int kMaximumConcurrentPings = 32;
constexpr int kProcessStartupTimeoutMs = 1000;
constexpr int kProcessShutdownGraceMs = 1500;
constexpr int kCancellationPollIntervalMs = 50;

using ProbeOutcome = NetworkScanner::ProbeOutcome;
using ProbeResult = NetworkScanner::ProbeResult;

quint32 maskForPrefix(int prefix)
{
    if (prefix <= 0 || prefix > 32)
        return 0;

    return 0xFFFFFFFFu << (32 - prefix);
}

ProbeResult pingHost(const QString &executable, const QString &ip, int timeoutMs,
                     const NetworkScanner::CancelCheck &shouldStop)
{
    QProcess process;
#ifdef Q_OS_WIN
    process.start(executable, {"-n", "1", "-w", QString::number(timeoutMs), ip});
#elif defined(Q_OS_MACOS)
    process.start(executable, {"-c", "1", "-W", QString::number(timeoutMs), ip});
#else
    // iputils expresses -W in seconds; round up to avoid cutting the requested wait short.
    process.start(executable, {"-c", "1", "-W",
                               QString::number(qMax(1, (timeoutMs + 999) / 1000)), ip});
#endif

    if (!process.waitForStarted(kProcessStartupTimeoutMs)) {
        const QProcess::ProcessError processError = process.error();
        if (process.state() != QProcess::NotRunning) {
            process.kill();
            process.waitForFinished();
        }
        return {ProbeOutcome::Failed,
                QString("ping işlemi başlatılamadı veya zamanında başlatılamadı: %1")
                    .arg(processError == QProcess::FailedToStart
                             ? process.errorString()
                             : QString("başlatma zaman aşımı"))};
    }

    QElapsedTimer elapsed;
    elapsed.start();
    const int processTimeoutMs = timeoutMs + kProcessShutdownGraceMs;

    while (process.state() != QProcess::NotRunning) {
        if (shouldStop && shouldStop()) {
            process.kill();
            process.waitForFinished();
            return {ProbeOutcome::Cancelled, {}};
        }

        if (elapsed.elapsed() >= processTimeoutMs) {
            process.kill();
            process.waitForFinished();
            return {ProbeOutcome::Failed,
                    "ping işlemi beklenen süre içinde tamamlanmadı."};
        }

        const int remainingMs = processTimeoutMs - static_cast<int>(elapsed.elapsed());
        process.waitForFinished(qMax(1, qMin(remainingMs, kCancellationPollIntervalMs)));
    }

    if (process.exitStatus() != QProcess::NormalExit) {
        return {ProbeOutcome::Failed,
                QString("ping işlemi beklenmedik biçimde sonlandı: %1").arg(process.errorString())};
    }

    return process.exitCode() == 0
        ? ProbeResult{ProbeOutcome::Reachable, {}}
        : ProbeResult{};
}
}

bool NetworkScanner::validateRequest(const ScanRequest &request, QString &error)
{
    error.clear();

    if (request.network.protocol() != QAbstractSocket::IPv4Protocol
        || request.network.isNull() || request.network.isLoopback()
        || request.network.isMulticast() || request.network == QHostAddress::AnyIPv4
        || request.network == QHostAddress::Broadcast) {
        error = "Geçerli bir IPv4 hedef ağı belirtilmelidir.";
        return false;
    }

    if (request.prefixLength < 20 || request.prefixLength > 30) {
        error = "Desteklenen ağ maskesi /20 ile /30 arasındadır.";
        return false;
    }

    if (request.timeoutMs < MinimumTimeoutMs || request.timeoutMs > MaximumTimeoutMs) {
        error = QString("Zaman aşımı %1–%2 ms arasında olmalıdır.")
                    .arg(MinimumTimeoutMs)
                    .arg(MaximumTimeoutMs);
        return false;
    }

    return true;
}

bool NetworkScanner::validateEnvironment(QString &error, const QStringList &searchPaths)
{
    error.clear();
    if (QStandardPaths::findExecutable("ping", searchPaths).isEmpty()) {
#ifdef Q_OS_LINUX
        error = "ping komutu bulunamadı. iputils paketini kurun.";
#elif defined(Q_OS_WIN)
        error = "Windows ping aracı bulunamadı. Sistem PATH ayarını kontrol edin.";
#elif defined(Q_OS_MACOS)
        error = "macOS ping aracı bulunamadı. Sistem PATH ayarını kontrol edin.";
#else
        error = "Bu platformda ping komutu bulunamadı.";
#endif
        return false;
    }
    return true;
}

bool NetworkScanner::parseCidr(const QString &cidr, ScanRequest &request, QString &error)
{
    error.clear();
    const QStringList parts = cidr.trimmed().split('/');
    if (parts.size() != 2 || parts.at(0).trimmed().isEmpty()
        || parts.at(1).trimmed().isEmpty()) {
        error = "CIDR biçimi geçersiz. Örnek: 192.168.1.0/24";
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
        error = "Tek noktaya yayın yapan bir IPv4 CIDR kullanın; desteklenen maske /20 ile /30 arasındadır.";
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
                                const ProbeFunction &probe)
{
    ScanReport report;
    if (!validateRequest(request, report.error))
        return report;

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

    if (!probe && !validateEnvironment(report.error))
        return report;

    const QString pingExecutable = probe ? QString() : QStandardPaths::findExecutable("ping");
    const quint32 network = request.network.toIPv4Address();
    const quint32 mask = maskForPrefix(request.prefixLength);
    const quint32 first = (network & mask) + 1;
    const quint32 last = (network | ~mask) - 1;

    QMutex resultMutex;
    QVector<ScanResult> found;
    QString firstError;
    std::atomic_bool abortForError{false};
    QThreadPool pool;
    pool.setMaxThreadCount(kMaximumConcurrentPings);

    const auto shouldStop = [&] {
        return cancelled() || abortForError.load(std::memory_order_relaxed);
    };

    // Keep only a fixed number of workers alive; do not enqueue thousands of per-host tasks.
    std::atomic<quint32> nextAddress{first};
    const int workerCount = qMin(kMaximumConcurrentPings, static_cast<int>(last - first + 1));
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
                        : pingHost(pingExecutable, ip, request.timeoutMs, shouldStop);
                } catch (const std::exception &exception) {
                    probeResult = {ProbeOutcome::Failed,
                                   QString("Keşif sağlayıcısı hata verdi: %1")
                                       .arg(QString::fromUtf8(exception.what()))};
                } catch (...) {
                    probeResult = {ProbeOutcome::Failed,
                                   "Keşif sağlayıcısı bilinmeyen bir hata verdi."};
                }

                if (probeResult.outcome == ProbeOutcome::Cancelled)
                    return;

                if (probeResult.outcome == ProbeOutcome::Failed) {
                    {
                        QMutexLocker lock(&resultMutex);
                        if (firstError.isEmpty())
                            firstError = probeResult.error.isEmpty()
                                ? "Keşif sağlayıcısı başarısız oldu."
                                : probeResult.error;
                    }
                    abortForError.store(true, std::memory_order_relaxed);
                    return;
                }

                if (probeResult.outcome != ProbeOutcome::Reachable || shouldStop())
                    continue;

                const ScanResult result{ip, {}, "Çevrimiçi"};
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
    std::sort(found.begin(), found.end(), [](const ScanResult &left, const ScanResult &right) {
        return QHostAddress(left.ip).toIPv4Address()
            < QHostAddress(right.ip).toIPv4Address();
    });
    report.results = std::move(found);
    report.error = std::move(firstError);
    report.cancelled = report.error.isEmpty() && cancelled();
    return report;
}
