#include "discovery_service.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QHostInfo>
#include <QVector>

#include <utility>

DiscoveryService::DiscoveryService(QObject *parent, Resolver resolver, Aborter aborter)
    : QObject(parent),
      m_resolver(resolver ? std::move(resolver)
                          : Resolver([](const QString &ip, QObject *context,
                                        Completion completion) {
                                return QHostInfo::lookupHost(
                                    ip, context,
                                    [completion = std::move(completion)](const QHostInfo &info) {
                                        completion(info.hostName(),
                                                   info.error() == QHostInfo::NoError);
                                    });
                            })),
      m_aborter(aborter ? std::move(aborter)
                        : Aborter([](int lookupId) {
                              QHostInfo::abortHostLookup(lookupId);
                          }))
{
}

DiscoveryService::~DiscoveryService()
{
    beginGeneration(m_generation + 1);
}

void DiscoveryService::beginGeneration(quint64 generation)
{
    QVector<int> lookupIds;
    lookupIds.reserve(m_activeLookups.size());
    for (const ActiveLookup &lookup : std::as_const(m_activeLookups)) {
        if (lookup.lookupId >= 0)
            lookupIds.push_back(lookup.lookupId);
    }

    m_activeLookups.clear();
    m_queue.clear();
    m_requestedIps.clear();
    m_generation = generation;
    m_drainSignalEmitted = true;

    for (const int lookupId : lookupIds)
        m_aborter(lookupId);
}

void DiscoveryService::requestReverseLookup(const QString &ip, quint64 generation)
{
    if (generation != m_generation)
        return;

    QHostAddress address;
    if (!address.setAddress(ip)
        || address.protocol() != QAbstractSocket::IPv4Protocol
        || address.isNull() || address.isLoopback() || address.isMulticast()
        || address.toIPv4Address() == 0 || address.toIPv4Address() == 0xffffffffU) {
        return;
    }

    const QString normalizedIp = address.toString();
    if (m_requestedIps.contains(normalizedIp)
        || m_requestedIps.size() >= MaxConcurrentReverseLookups + MaxQueuedReverseLookups) {
        return;
    }

    m_requestedIps.insert(normalizedIp);
    m_queue.enqueue({normalizedIp, generation});
    m_drainSignalEmitted = false;
    startQueuedLookups();
}

int DiscoveryService::pendingLookupCount() const
{
    return m_queue.size() + m_activeLookups.size();
}

void DiscoveryService::startQueuedLookups()
{
    while (!m_queue.isEmpty()
           && m_activeLookups.size() < MaxConcurrentReverseLookups) {
        const QueuedLookup request = m_queue.dequeue();
        if (request.generation != m_generation)
            continue;

        const quint64 token = m_nextToken++;
        m_activeLookups.insert(token, {request.ip, request.generation, -1});

        int lookupId = -1;
        try {
            lookupId = m_resolver(
                request.ip, this,
                [this, token](const QString &hostname, bool succeeded) {
                    completeLookup(token, hostname, succeeded);
                });
        } catch (...) {
            m_activeLookups.remove(token);
            continue;
        }

        auto active = m_activeLookups.find(token);
        if (active == m_activeLookups.end())
            continue;

        if (lookupId < 0) {
            m_activeLookups.erase(active);
            continue;
        }

        active->lookupId = lookupId;
    }

    if (m_queue.isEmpty() && m_activeLookups.isEmpty() && !m_drainSignalEmitted) {
        m_drainSignalEmitted = true;
        emit generationLookupsFinished(m_generation);
    }
}

void DiscoveryService::completeLookup(quint64 token, const QString &hostname, bool succeeded)
{
    const auto active = m_activeLookups.find(token);
    if (active == m_activeLookups.end())
        return;

    const ActiveLookup request = active.value();
    m_activeLookups.erase(active);

    const QString normalizedHostname = hostname.trimmed();
    if (request.generation == m_generation && succeeded
        && !normalizedHostname.isEmpty()
        && normalizedHostname.compare(request.ip, Qt::CaseInsensitive) != 0) {
        emit hostnameResolved(request.ip, normalizedHostname);
    }

    startQueuedLookups();
}
