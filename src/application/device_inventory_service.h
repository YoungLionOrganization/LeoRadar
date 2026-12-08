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

    void publishDevice(const Device &device);
    void publishDevices(const QVector<Device> &devices);
    bool removeDevice(const QHostAddress &address);
    bool mergeObservation(const DeviceObservation &observation, QString &error);
    std::optional<Device> find(const QHostAddress &address) const;
    QVector<Device> snapshot() const;
    qsizetype size() const;
    bool isEmpty() const;
    void clear();

signals:
    void deviceUpdated(const Device &device);
    void deviceRemoved(const QHostAddress &address);
    void inventoryCleared();
    void inventoryChanged(qsizetype deviceCount);

private:
    DeviceRegistry m_registry;
};
