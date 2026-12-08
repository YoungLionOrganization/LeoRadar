#pragma once

#include <QObject>
#include <QQueue>
#include <QSet>
#include <QString>
#include <QHash>

#include <functional>

class DiscoveryService final : public QObject
{
    Q_OBJECT

public:
    static constexpr int MaxConcurrentReverseLookups = 8;
    static constexpr int MaxQueuedReverseLookups = 4096;

    using Completion = std::function<void(const QString &hostname, bool succeeded)>;
    // Resolver callbacks must run on the context thread and be suppressed when it is destroyed.
    using Resolver = std::function<int(const QString &ip, QObject *context,
                                       Completion completion)>;
    using Aborter = std::function<void(int lookupId)>;

    explicit DiscoveryService(QObject *parent = nullptr,
                              Resolver resolver = {},
                              Aborter aborter = {});
    ~DiscoveryService() override;

    void beginGeneration(quint64 generation);
    void requestReverseLookup(const QString &ip, quint64 generation);
    int pendingLookupCount() const;

signals:
    void hostnameResolved(const QString &ip, const QString &hostname);
    void generationLookupsFinished(quint64 generation);

private:
    struct QueuedLookup
    {
        QString ip;
        quint64 generation{};
    };

    struct ActiveLookup
    {
        QString ip;
        quint64 generation{};
        int lookupId{-1};
    };

    void startQueuedLookups();
    void completeLookup(quint64 token, const QString &hostname, bool succeeded);

    Resolver m_resolver;
    Aborter m_aborter;
    QQueue<QueuedLookup> m_queue;
    QSet<QString> m_requestedIps;
    QHash<quint64, ActiveLookup> m_activeLookups;
    quint64 m_generation{0};
    quint64 m_nextToken{1};
    bool m_drainSignalEmitted{true};
};
