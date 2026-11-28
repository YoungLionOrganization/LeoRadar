#include "scanner.h"

#include <QHostInfo>
#include <QProcess>
#include <QtConcurrent>
#include <QThreadPool>
#include <atomic>
#include <functional>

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
#else
    process.start("ping", {"-c", "1", "-W",
                           QString::number(qMax(1, timeoutMs / 1000)), ip});
#endif
    if (!process.waitForStarted(1000)) return false;
    if (!process.waitForFinished(timeoutMs + 1200)) {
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
    if (parts.size() != 2) {
        error = "CIDR biçimi geçersiz. Örnek: 192.168.1.0/24";
        return false;
    }

    QHostAddress address;
    bool prefixOk = false;
    const int prefix = parts.at(1).toInt(&prefixOk);
    if (!address.setAddress(parts.at(0)) || address.protocol() != QAbstractSocket::IPv4Protocol
        || !prefixOk || prefix < 16 || prefix > 30) {
        error = "IPv4 CIDR kullanın; desteklenen ağ maskesi /16 ile /30 arasındadır.";
        return false;
    }

    const quint32 network = address.toIPv4Address() & maskForPrefix(prefix);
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
                                         const std::function<bool()> &shouldCancel,
                                         const std::function<void(const ScanResult &)> &onResult)
{
    const quint32 network = request.network.toIPv4Address();
    const quint32 mask = maskForPrefix(request.prefixLength);
    const quint32 first = (network & mask) + 1;
    const quint32 last = (network | ~mask) - 1;
    const int count = int(last - first + 1);

    QVector<ScanResult> found;
    QMutex mutex;
    QThreadPool pool;
    pool.setMaxThreadCount(32);
    QWaitCondition done;
    int remaining = count;

    for (quint32 value = first; value <= last; ++value) {
        if (shouldCancel()) break;
        const QString ip = QHostAddress(value).toString();
        QtConcurrent::run(&pool, [&, ip] {
            if (!shouldCancel() && pingHost(ip, request.timeoutMs)) {
                ScanResult result{ip, QHostInfo::fromName(ip).hostName(), "Çevrimiçi"};
                if (result.hostname == ip) result.hostname.clear();
                {
                    QMutexLocker lock(&mutex);
                    found.append(result);
                }
                onResult(result);
            }
            {
                QMutexLocker lock(&mutex);
                --remaining;
                done.wakeAll();
            }
        });
    }

    {
        QMutexLocker lock(&mutex);
        while (remaining > 0 && !shouldCancel())
            done.wait(&mutex, 100);
    }
    pool.waitForDone();
    return found;
}
