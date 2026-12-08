#pragma once

#include "device.h"

#include <QHostAddress>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <optional>

struct ScanResult
{
    QString ip;
    QString hostname;
    QString status;
    std::optional<double> latencyMs{};
    QDateTime observedUtc;
};

struct ScanRequest
{
    QHostAddress network;
    int prefixLength{24};
    int timeoutMs{1000};
    int interfaceIndex{0};
    int concurrency{32};
    bool readNeighborTable{true};
    bool resolveHostnames{true};
    bool activeArp{false};
    bool localServices{false};
    // Set only for live sessions that pin a custom CIDR to its initial route.
    bool enforceIcmpBinding{false};
    int icmpInterfaceIndex{0};
    QString icmpInterfaceName;
    QHostAddress icmpSourceAddress;
};

enum class DiscoveryProviderState
{
    NotRequested,
    Completed,
    Degraded,
    Failed,
    NotRun,
    Cancelled
};

struct DiscoveryProviderStatus
{
    DiscoveryProviderState state{DiscoveryProviderState::NotRequested};
    quint32 observationCount{0};
    QDateTime lastObservationUtc;
    QDateTime completedUtc;
    QString error;
};

struct ScanReport
{
    QVector<ScanResult> results;
    QMap<DiscoveryProvider, DiscoveryProviderStatus> providerStatuses;
    QString error;
    bool cancelled{false};
    quint32 completedTargets{0};
    quint32 totalTargets{0};
    QVector<DeviceObservation> neighborObservations;
    QString neighborError;
};

QString discoveryProviderName(DiscoveryProvider provider);
QString discoveryProviderStateName(DiscoveryProviderState state);

class NetworkScanner
{
public:
    static constexpr int MinimumConcurrency = 1;
    static constexpr int MaximumConcurrency = 32;
    static constexpr int MinimumTimeoutMs = 100;
    static constexpr int MaximumTimeoutMs = 10000;

    // The cancellation predicate, result callback and optional probe may be invoked
    // concurrently from worker threads; all supplied callbacks must be thread-safe.
    // Progress notifications are serialized but still run on worker threads;
    // UI callbacks must queue their work onto the GUI thread.
    using CancelCheck = std::function<bool()>;
    using ResultCallback = std::function<void(const ScanResult &)>;
    using ProgressCallback = std::function<void(quint32 completed, quint32 total)>;

    enum class ProbeOutcome
    {
        Reachable,
        NoResponse,
        Cancelled,
        Failed
    };

    struct ProbeResult
    {
        ProbeOutcome outcome{ProbeOutcome::NoResponse};
        QString error;
        std::optional<double> latencyMs{};
    };

    // Optional injected probe for deterministic tests and future discovery backends.
    // Like the other callbacks, it may be called concurrently and must be thread-safe.
    using ProbeFunction = std::function<ProbeResult(
        const QString &ip, int timeoutMs, const CancelCheck &shouldStop)>;

    static bool parseCidr(const QString &cidr, ScanRequest &request, QString &error);
    static bool validateRequest(const ScanRequest &request, QString &error);
    static bool validateEnvironment(QString &error, const QStringList &searchPaths = {});

    // Synchronous operation: call from a background thread, never from the GUI thread.
    static ScanReport scan(const ScanRequest &request,
                           const CancelCheck &shouldCancel,
                           const ResultCallback &onResult = {},
                           const ProbeFunction &probe = {},
                           const ProgressCallback &onProgress = {});
};
