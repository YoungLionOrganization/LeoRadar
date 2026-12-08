#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <windows.h>
#  include <iphlpapi.h>
#  include <icmpapi.h>
#endif

#include "icmp_probe.h"
#include <QCoreApplication>

#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QHostAddress>
#if !defined(Q_OS_WIN)
#  include <QProcess>
#  include <QProcessEnvironment>
#  include <QLocale>
#  include <QRegularExpression>
#endif
#include <QtEndian>

#if !defined(Q_OS_WIN)
#  include <cmath>
#endif

namespace {
#if !defined(Q_OS_WIN)
constexpr int kProcessStartupTimeoutMs = 1000;
constexpr int kProcessShutdownGraceMs = 1500;
constexpr int kCancellationPollIntervalMs = 50;
#endif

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

#if !defined(Q_OS_WIN)
QStringList pingArguments(const QString &ip, int timeoutMs, const QString &interfaceName)
{
#if defined(Q_OS_MACOS)
    QStringList arguments{"-n", "-c", "1", "-W", QString::number(timeoutMs)};
    if (!interfaceName.isEmpty())
        arguments << "-b" << interfaceName;
#else
    // iputils accepts fractional seconds; preserve the UI's millisecond timeout.
    QStringList arguments{"-n", "-c", "1", "-W",
                          QString::number(timeoutMs / 1000.0, 'f', 3)};
    if (!interfaceName.isEmpty())
        arguments << "-I" << interfaceName;
#endif
    arguments << ip;
    return arguments;
}

std::optional<double> parseLatency(const QByteArray &output)
{
    static const QRegularExpression expression(
        QStringLiteral(R"(\btime\s*([=<])\s*([0-9]+(?:[.,][0-9]+)?)\s*ms\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const QString text = QString::fromLocal8Bit(output);
    const auto match = expression.match(text);
    if (!match.hasMatch())
        return std::nullopt;

    bool ok = false;
    const QString numeric = QString(match.captured(2)).replace(',', '.');
    const double value = QLocale::c().toDouble(numeric, &ok);
    if (!ok || !std::isfinite(value) || value < 0.0)
        return std::nullopt;
    // A censored result (time<1 ms) provides only an upper bound. Preserve
    // that conservative bound rather than inventing a fractional measurement.
    return value;
}

NetworkScanner::ProbeResult classifyExitCode(int exitCode, const QByteArray &output)
{
    using Outcome = NetworkScanner::ProbeOutcome;

    if (exitCode == 0)
        return {Outcome::Reachable, {}, parseLatency(output)};

#if defined(Q_OS_LINUX)
    if (exitCode == 1)
        return {Outcome::NoResponse, {}};
#elif defined(Q_OS_MACOS)
    if (exitCode == 2)
        return {Outcome::NoResponse, {}};
#endif
    return {Outcome::Failed,
            QString(QCoreApplication::translate("LeoRadar", "ping işlemi beklenmeyen çıkış koduyla sonlandı: %1")).arg(exitCode)};
}
#endif
}

#if defined(Q_OS_WIN)
namespace {
NetworkScanner::ProbeResult runWindowsIcmp(
    const QString &ip,
    int timeoutMs,
    const NetworkScanner::CancelCheck &shouldStop,
    const QHostAddress &sourceAddress)
{
    using Outcome = NetworkScanner::ProbeOutcome;

    if (cancellationRequested(shouldStop))
        return {Outcome::Cancelled, {}};

    QHostAddress target(ip.trimmed());
    const IPAddr destination = static_cast<IPAddr>(
        qToBigEndian(target.toIPv4Address()));

    HANDLE handle = IcmpCreateFile();
    if (handle == INVALID_HANDLE_VALUE) {
        const DWORD errorCode = GetLastError();
        return {Outcome::Failed,
                QString(QCoreApplication::translate(
                    "LeoRadar", "Windows ICMP oturumu açılamadı (sistem hata kodu: %1)."))
                    .arg(errorCode)};
    }

    struct IcmpHandleGuard final {
        HANDLE value;
        ~IcmpHandleGuard() { IcmpCloseHandle(value); }
    } handleGuard{handle};

    const QByteArray payload("LeoRadar");
#if defined(_WIN64)
    using IcmpReply = ICMP_ECHO_REPLY32;
#else
    using IcmpReply = ICMP_ECHO_REPLY;
#endif
    const DWORD replyBufferSize = static_cast<DWORD>(
        sizeof(IcmpReply) + payload.size() + 8);
    QByteArray replyBuffer(static_cast<qsizetype>(replyBufferSize), '\0');

    // IcmpSendEcho is synchronous, but the timeout is strictly bounded by
    // NetworkScanner::MaximumTimeoutMs. Cancellation is checked immediately
    // before and after the native call.
    const DWORD replyCount = sourceAddress.isNull()
        ? IcmpSendEcho(
              handle, destination,
              const_cast<char *>(payload.constData()),
              static_cast<WORD>(payload.size()), nullptr,
              replyBuffer.data(), replyBufferSize,
              static_cast<DWORD>(timeoutMs))
        : IcmpSendEcho2Ex(
              handle, nullptr, nullptr, nullptr,
              static_cast<IPAddr>(qToBigEndian(sourceAddress.toIPv4Address())),
              destination,
              const_cast<char *>(payload.constData()),
              static_cast<WORD>(payload.size()), nullptr,
              replyBuffer.data(), replyBufferSize,
              static_cast<DWORD>(timeoutMs));

    if (cancellationRequested(shouldStop))
        return {Outcome::Cancelled, {}};

    if (replyCount > 0) {
        const auto *reply = reinterpret_cast<const IcmpReply *>(replyBuffer.constData());
        if (reply->Status == IP_SUCCESS) {
            return {Outcome::Reachable, {}, static_cast<double>(reply->RoundTripTime)};
        }

        // The API returned a valid ICMP reply structure, but the destination
        // did not return a successful echo response (for example, timeout or
        // an ICMP unreachable response).
        return {Outcome::NoResponse, {}};
    }

    const DWORD errorCode = GetLastError();
    if (errorCode == IP_REQ_TIMED_OUT)
        return {Outcome::NoResponse, {}};

    return {Outcome::Failed,
            QString(QCoreApplication::translate(
                "LeoRadar", "Windows ICMP isteği başarısız oldu (sistem hata kodu: %1)."))
                .arg(errorCode)};
}
}
#endif

NetworkScanner::ProbeResult IcmpProbe::run(
    const QString &executable,
    const QString &ip,
    int timeoutMs,
    const NetworkScanner::CancelCheck &shouldStop,
    const QString &interfaceName,
    const QHostAddress &sourceAddress)
{
    using Outcome = NetworkScanner::ProbeOutcome;

    if (cancellationRequested(shouldStop))
        return {Outcome::Cancelled, {}};

#if defined(Q_OS_WIN)
    Q_UNUSED(executable);
#else
    if (executable.trimmed().isEmpty())
        return {Outcome::Failed, QCoreApplication::translate("LeoRadar", "ping çalıştırılabilir dosyasının yolu boş olamaz.")};
#endif

    if (!isValidTarget(ip))
        return {Outcome::Failed, QCoreApplication::translate("LeoRadar", "ICMP keşfi için tek noktaya yayın yapan geçerli bir IPv4 adresi gerekir.")};

    if (interfaceName.trimmed().isEmpty() != sourceAddress.isNull()
        || (!sourceAddress.isNull()
            && sourceAddress.protocol() != QAbstractSocket::IPv4Protocol)) {
        return {Outcome::Failed,
                QCoreApplication::translate("LeoRadar", "ICMP arayüz ve kaynak adresi eşleşmesi geçersiz.")};
    }

    if (timeoutMs < NetworkScanner::MinimumTimeoutMs
        || timeoutMs > NetworkScanner::MaximumTimeoutMs) {
        return {Outcome::Failed,
                QString(QCoreApplication::translate("LeoRadar", "ICMP zaman aşımı %1–%2 ms arasında olmalıdır."))
                    .arg(NetworkScanner::MinimumTimeoutMs)
                    .arg(NetworkScanner::MaximumTimeoutMs)};
    }

#if defined(Q_OS_WIN)
    return runWindowsIcmp(ip, timeoutMs, shouldStop, sourceAddress);
#else
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    environment.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.start(executable, pingArguments(ip.trimmed(), timeoutMs, interfaceName));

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
#endif
}
