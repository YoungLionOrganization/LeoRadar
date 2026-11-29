#include "scanner.h"

#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QRunnable>

#include <atomic>

namespace {
constexpr int kMaximumConcurrentPings = 32;
constexpr int kProcessStartupTimeoutMs = 1000;
constexpr int kProcessShutdownGraceMs = 1500;
constexpr int kCancellationPollIntervalMs = 50;

quint32 maskForPrefix(int prefix)
{
    if (prefix <= 0 || prefix > 32)
        return 0;

    return 0xFFFFFFFFu << (32 - prefix);
}

bool pingHost(const QString &executable, const QString &ip, int timeoutMs,
              const NetworkScanner::CancelCheck &shouldCancel)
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

    if (!process.waitForStarted(kProcessStartupTimeoutMs))
        return false;

    QElapsedTimer elapsed;
    elapsed.start();
    const int processTimeoutMs = timeoutMs + kProcessShutdownGraceMs;

    while (process.state() != QProcess::NotRunning) {
        if ((shouldCancel && shouldCancel()) || elapsed.elapsed() >= processTimeoutMs) {
            process.kill();
            process.waitForFinished();
            return false;
        }

        const int remainingMs = processTimeoutMs - static_cast<int>(elapsed.elapsed());
        process.waitForFinished(qMax(1, qMin(remainingMs, kCancellationPollIntervalMs)));
    }

    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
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

bool NetworkScanner::validateEnvironment(QString &error)
{
    error.clear();
    if (QStandardPaths::findExecutable("ping").isEmpty()) {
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

QVector<ScanResult> NetworkScanner::scan(const ScanRequest &request,
                                         const CancelCheck &shouldCancel,
                                         const ResultCallback &onResult)
{
    QString validationError;
    if (!validateRequest(request, validationError))
        return {};

    const auto cancelled = [&shouldCancel] {
        if (!shouldCancel)
            return false;
        try {
            return shouldCancel();
        } catch (...) {
            return true;
        }
    };
    if (cancelled())
        return {};

    QString environmentError;
    if (!validateEnvironment(environmentError))
        return {};

    const QString pingExecutable = QStandardPaths::findExecutable("ping");

    const quint32 network = request.network.toIPv4Address();
    const quint32 mask = maskForPrefix(request.prefixLength);
    const quint32 first = (network & mask) + 1;
    const quint32 last = (network | ~mask) - 1;

    QVector<ScanResult> found;
    QMutex resultsMutex;
    QThreadPool pool;
    pool.setMaxThreadCount(kMaximumConcurrentPings);

    // Keep only a fixed number of workers alive; do not enqueue thousands of per-host tasks.
    std::atomic<quint32> nextAddress{first};
    const int workerCount = qMin(kMaximumConcurrentPings, static_cast<int>(last - first + 1));
    for (int worker = 0; worker < workerCount; ++worker) {
        pool.start(QRunnable::create([&] {
            while (!cancelled()) {
                const quint32 value = nextAddress.fetch_add(1, std::memory_order_relaxed);
                if (value > last)
                    return;

                const QString ip = QHostAddress(value).toString();
                if (!pingHost(pingExecutable, ip, request.timeoutMs, cancelled) || cancelled())
                    continue;

                const ScanResult result{ip, {}, "Çevrimiçi"};
                {
                    QMutexLocker lock(&resultsMutex);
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

    // Each worker exits after exhausting the target range or observing cancellation.
    pool.waitForDone();
    return found;
}
