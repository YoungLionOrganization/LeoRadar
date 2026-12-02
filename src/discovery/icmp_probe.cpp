#include "icmp_probe.h"
#include <QCoreApplication>

#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QProcess>
#include <QLocale>
#include <QRegularExpression>

#include <cmath>

namespace {
constexpr int kProcessStartupTimeoutMs = 1000;
constexpr int kProcessShutdownGraceMs = 1500;
constexpr int kCancellationPollIntervalMs = 50;

bool cancellationRequested(const NetworkScanner::CancelCheck &shouldStop)
{
    if (!shouldStop)
        return false;
    try {
        return shouldStop();
    } catch (...) {
        // A broken cancellation callback must fail closed: do not start more work.
        return true;
    }
}

bool isValidTarget(const QString &ip)
{
    QHostAddress address;
    if (!address.setAddress(ip.trimmed())
        || address.protocol() != QAbstractSocket::IPv4Protocol
        || address.isNull() || address.isLoopback() || address.isMulticast()
        || address == QHostAddress::AnyIPv4 || address == QHostAddress::Broadcast)
        return false;
    return true;
}

QStringList pingArguments(const QString &ip, int timeoutMs)
{
#ifdef Q_OS_WIN
    return {"-n", "1", "-w", QString::number(timeoutMs), ip};
#elif defined(Q_OS_MACOS)
    return {"-n", "-c", "1", "-W", QString::number(timeoutMs), ip};
#else
    // iputils accepts fractional seconds; preserve the UI's millisecond timeout.
    return {"-n", "-c", "1", "-W",
            QString::number(timeoutMs / 1000.0, 'f', 3), ip};
#endif
}

std::optional<double> parseLatency(const QByteArray &output)
{
    static const QRegularExpression expression(
        QStringLiteral(R"(\btime\s*=\s*([0-9]+(?:[.,][0-9]+)?)\s*ms\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const QString text = QString::fromLocal8Bit(output);
    const auto match = expression.match(text);
    if (!match.hasMatch())
        return std::nullopt;

    bool ok = false;
    const QString numeric = QString(match.captured(1)).replace(',', '.');
    const double value = QLocale::c().toDouble(numeric, &ok);
    if (!ok || !std::isfinite(value) || value < 0.0)
        return std::nullopt;
    return value;
}

NetworkScanner::ProbeResult classifyExitCode(int exitCode, const QByteArray &output)
{
    using Outcome = NetworkScanner::ProbeOutcome;

    if (exitCode == 0)
        return {Outcome::Reachable, {}, parseLatency(output)};

#if defined(Q_OS_WIN)
    Q_UNUSED(exitCode);
    // Windows ping.exe does not document a stable exit-code contract.
    // Preserve its established non-zero-as-no-reply behavior until the
    // native ICMP API replaces this process backend.
    return {Outcome::NoResponse, {}};
#else
#if defined(Q_OS_LINUX)
    if (exitCode == 1)
        return {Outcome::NoResponse, {}};
#elif defined(Q_OS_MACOS)
    if (exitCode == 2)
        return {Outcome::NoResponse, {}};
#endif
    return {Outcome::Failed,
            QString(QCoreApplication::translate("LeoRadar", "ping işlemi beklenmeyen çıkış koduyla sonlandı: %1")).arg(exitCode)};
#endif
}
}

NetworkScanner::ProbeResult IcmpProbe::run(
    const QString &executable,
    const QString &ip,
    int timeoutMs,
    const NetworkScanner::CancelCheck &shouldStop)
{
    using Outcome = NetworkScanner::ProbeOutcome;

    if (cancellationRequested(shouldStop))
        return {Outcome::Cancelled, {}};

    if (executable.trimmed().isEmpty())
        return {Outcome::Failed, QCoreApplication::translate("LeoRadar", "ping çalıştırılabilir dosyasının yolu boş olamaz.")};

    if (!isValidTarget(ip))
        return {Outcome::Failed, QCoreApplication::translate("LeoRadar", "ICMP keşfi için tek noktaya yayın yapan geçerli bir IPv4 adresi gerekir.")};

    if (timeoutMs < NetworkScanner::MinimumTimeoutMs
        || timeoutMs > NetworkScanner::MaximumTimeoutMs) {
        return {Outcome::Failed,
                QString(QCoreApplication::translate("LeoRadar", "ICMP zaman aşımı %1–%2 ms arasında olmalıdır."))
                    .arg(NetworkScanner::MinimumTimeoutMs)
                    .arg(NetworkScanner::MaximumTimeoutMs)};
    }

    QProcess process;
    process.start(executable, pingArguments(ip.trimmed(), timeoutMs));

    if (!process.waitForStarted(kProcessStartupTimeoutMs)) {
        const QProcess::ProcessError processError = process.error();
        if (process.state() != QProcess::NotRunning) {
            process.kill();
            process.waitForFinished();
        }
        return {Outcome::Failed,
                QString(QCoreApplication::translate("LeoRadar", "ping işlemi başlatılamadı veya zamanında başlatılamadı: %1"))
                    .arg(processError == QProcess::FailedToStart
                             ? process.errorString()
                             : QString(QCoreApplication::translate("LeoRadar", "başlatma zaman aşımı")))};
    }

    QElapsedTimer elapsed;
    elapsed.start();
    const int processTimeoutMs = timeoutMs + kProcessShutdownGraceMs;

    while (process.state() != QProcess::NotRunning) {
        if (cancellationRequested(shouldStop)) {
            process.kill();
            process.waitForFinished();
            return {Outcome::Cancelled, {}};
        }

        if (elapsed.elapsed() >= processTimeoutMs) {
            process.kill();
            process.waitForFinished();
            return {Outcome::Failed,
                    QCoreApplication::translate("LeoRadar", "ping işlemi beklenen süre içinde tamamlanmadı.")};
        }

        const int remainingMs = processTimeoutMs - static_cast<int>(elapsed.elapsed());
        process.waitForFinished(qMax(1, qMin(remainingMs, kCancellationPollIntervalMs)));
    }

    if (process.exitStatus() != QProcess::NormalExit) {
        return {Outcome::Failed,
                QString(QCoreApplication::translate("LeoRadar", "ping işlemi beklenmedik biçimde sonlandı: %1")).arg(process.errorString())};
    }

    const QByteArray output = process.readAllStandardOutput() + process.readAllStandardError();
    return classifyExitCode(process.exitCode(), output);
}
