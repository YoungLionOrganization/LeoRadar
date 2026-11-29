#pragma once

#include <QHostAddress>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

struct ScanResult
{
    QString ip;
    QString hostname;
    QString status;
};

struct ScanRequest
{
    QHostAddress network;
    int prefixLength{24};
    int timeoutMs{1000};
};

struct ScanReport
{
    QVector<ScanResult> results;
    QString error;
    bool cancelled{false};
};

class NetworkScanner
{
public:
    static constexpr int MinimumTimeoutMs = 100;
    static constexpr int MaximumTimeoutMs = 10000;

    // Both callbacks may be invoked concurrently from worker threads and must be thread-safe.
    // UI callbacks must queue their work onto the GUI thread.
    using CancelCheck = std::function<bool()>;
    using ResultCallback = std::function<void(const ScanResult &)>;

    static bool parseCidr(const QString &cidr, ScanRequest &request, QString &error);
    static bool validateRequest(const ScanRequest &request, QString &error);
    static bool validateEnvironment(QString &error, const QStringList &searchPaths = {});

    // Synchronous operation: call from a background thread, never from the GUI thread.
    static ScanReport scan(const ScanRequest &request,
                           const CancelCheck &shouldCancel,
                           const ResultCallback &onResult = {});
};
