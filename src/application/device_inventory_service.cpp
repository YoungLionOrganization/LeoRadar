#include "device_inventory_service.h"

DeviceInventoryService::DeviceInventoryService(QObject *parent)
    : QObject(parent)
{
}

bool DeviceInventoryService::mergeObservation(const DeviceObservation &observation,
                                              QString &error)
{
    if (!m_registry.merge(observation, error))
        return false;

    const auto device = m_registry.find(observation.address);
    if (!device)
        return false;

    emit deviceUpdated(*device);
    emit inventoryChanged(m_registry.size());
    return true;
}

void DeviceInventoryService::publishDevice(const Device &device)
{
    publishDevices({device});
}

void DeviceInventoryService::publishDevices(const QVector<Device> &devices)
{
    if (devices.isEmpty()) return;
    for (const auto &device:devices) {
        m_registry.replace(device);
        emit deviceUpdated(device);
    }
    emit inventoryChanged(m_registry.size());
}

bool DeviceInventoryService::removeDevice(const QHostAddress &address)
{
    if (!m_registry.remove(address))
        return false;

    emit deviceRemoved(address);
    emit inventoryChanged(m_registry.size());
    return true;
}

std::optional<Device> DeviceInventoryService::find(const QHostAddress &address) const
{
    const Device *device = m_registry.find(address);
    if (!device)
        return std::nullopt;

    return *device;
}

QVector<Device> DeviceInventoryService::snapshot() const
{
    return m_registry.snapshot();
}

qsizetype DeviceInventoryService::size() const
{
    return m_registry.size();
}

bool DeviceInventoryService::isEmpty() const
{
    return m_registry.isEmpty();
}

void DeviceInventoryService::clear()
{
    m_registry.clear();
    emit inventoryCleared();
    emit inventoryChanged(0);
}
