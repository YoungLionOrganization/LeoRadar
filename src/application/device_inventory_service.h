#pragma once

#include "device.h"

#include <QObject>
#include <QVector>

#include <optional>

class DeviceInventoryService final : public QObject
{
    Q_OBJECT

public:
    explicit DeviceInventoryService(QObject *parent = nullptr);

    bool mergeObservation(const DeviceObservation &observation, QString &error);
    std::optional<Device> find(const QHostAddress &address) const;
    QVector<Device> snapshot() const;
    qsizetype size() const;
    bool isEmpty() const;
    void clear();

signals:
    void deviceUpdated(const Device &device);
    void inventoryCleared();
    void inventoryChanged(qsizetype deviceCount);

private:
    DeviceRegistry m_registry;
};
