#include "scanner.h"

#include <QHostInfo>
#include <QProcess>
#include <QThreadPool>
#include <QMutex>
#include <QMutexLocker>
#include <QWaitCondition>
#include <QRunnable>

namespace {
quint32 maskForPrefix(int prefix)
{
    if (prefix == 0) return 0;
    return 0xFFFFFFFFu << (32 - prefix);
}

bool pingHost(const QString &ip, int timeoutMs)
{
    QProcess process;
#ifdef Q_OS_WIN
    process.start("ping", {"-n", "1", "-w", QString::number(timeoutMs), ip});
#elif defined(Q_OS_MACOS)
    process.start("ping", {"-c", "1", "-W", QString::number(timeoutMs), ip});
#else
    process.start("ping", {"-c", "1", "-W",
                           QString::number(qMax(1, (timeoutMs + 999) / 1000)), ip});
#endif
    if (!process.waitForStarted(1000)) return false;
    if (!process.waitForFinished(timeoutMs + 1500)) {
        process.kill();
        process.waitForFinished();
        return false;
    }
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}
}

bool NetworkScanner::parseCidr(const QString &cidr, ScanRequest &request, QString &error)
{
    const QStringList parts = cidr.trimmed().split('/');
    if (parts.size() != 2 || parts.at(0).isEmpty() || parts.at(1).isEmpty()) {
        error = "CIDR biçimi geçersiz. Örnek: 192.168.1.0/24";
        return false;
    }

    QHostAddress address;
    bool prefixOk = false;
    const int prefix = parts.at(1).toInt(&prefixOk);
    if (!address.setAddress(parts.at(0)) || address.protocol() != QAbstractSocket::IPv4Protocol
        || !prefixOk || prefix < 20 || prefix > 30) {
        error = "IPv4 CIDR kullanın; desteklenen ağ maskesi /20 ile /30 arasındadır.";
        return false;
    }

    const quint32 mask = maskForPrefix(prefix);
    const quint32 network = address.toIPv4Address() & mask;
    const quint64 hostCount = (quint64(1) << (32 - prefix)) - 2;
    if (hostCount > 4094) {
        error = "Tek taramada en fazla 4094 adres desteklenir.";
        return false;
    }

    request.network = QHostAddress(network);
    request.prefixLength = prefix;
    return true;
}

QVector<ScanResult> NetworkScanner::scan(const ScanRequest &request,
                                         const CancelCheck &shouldCancel,
                                         const ResultCallback &onResult)
{
    const auto cancelled = [&shouldCancel] {
        return shouldCancel && shouldCancel();
    };

    const quint32 network = request.network.toIPv4Address();
    const quint32 mask = maskForPrefix(request.prefixLength);
    const quint32 first = (network & mask) + 1;
    const quint32 last = (network | ~mask) - 1;

    QVector<ScanResult> found;
    QMutex mutex;
    QWaitCondition done;
    QThreadPool pool;
    pool.setMaxThreadCount(32);
    int remaining = 0;

    for (quint32 value = first; value <= last && !cancelled(); ++value) {
        const QString ip = QHostAddress(value).toString();
        {
            QMutexLocker lock(&mutex);
            ++remaining;
        }

        pool.start(QRunnable::create([&, ip] {
            if (!cancelled() && pingHost(ip, request.timeoutMs)) {
                ScanResult result{ip, {}, "Çevrimiçi"};
                const QString hostname = QHostInfo::fromName(ip).hostName();
                if (hostname != ip) result.hostname = hostname;

                {
                    QMutexLocker lock(&mutex);
                    found.append(result);
                }

                // The callback is invoked from worker threads. UI consumers must
                // marshal updates to their GUI thread (for example, queued invokeMethod).
                if (onResult) onResult(result);
            }

            QMutexLocker lock(&mutex);
            --remaining;
            done.wakeAll();
        }));
    }

    {
        QMutexLocker lock(&mutex);
        while (remaining > 0)
            done.wait(&mutex, 100);
    }
    pool.waitForDone();
    return found;
}
