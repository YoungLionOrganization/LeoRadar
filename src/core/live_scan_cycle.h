#pragma once
#include "device.h"
#include "scanner.h"

#include <QSet>

// One scan's evidence is isolated from the retained display inventory.
class LiveScanCycle final {
public:
    void setPreviousInventory(const QVector<Device> &devices);
    bool observe(const DeviceObservation &observation, const QDateTime &now, QString &error);
    const Device *find(const QHostAddress &address) const { return m_current.find(address); }
    QVector<Device> observations() const { return m_current.snapshot(); }
    qsizetype size() const { return m_current.size(); }
    // Old IPs superseded by the same validated unicast MAC at another current IP.
    // Only complete rounds can retire an address; current multi-IP observations remain.
    QVector<QHostAddress> movedAddresses(const QVector<Device> &previous,
                                         const ScanReport &report) const;
    // Incomplete/cancelled scans cannot establish an absence.
    QVector<Device> missed(const QVector<Device> &previous, const ScanReport &report) const;
private:
    DeviceRegistry m_current;
    QMap<quint32, Device> m_previousIdentity;
    QSet<quint32> m_currentPositiveAddresses;
    QMap<quint32, QString> m_currentMacEvidence;
};
