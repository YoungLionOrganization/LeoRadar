#include "physical_map.h"
#include "network_map.h"
#include <QJsonArray>
#include <QUuid>
#include <cmath>

namespace {
bool validPosition(QPointF p)
{
    return std::isfinite(p.x()) && std::isfinite(p.y())
        && p.x() >= 0 && p.x() <= 1 && p.y() >= 0 && p.y() <= 1;
}
bool validId(const QString &id)
{
    const auto uuid = QUuid(id);
    return !uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == id;
}
}

bool PhysicalMap::hasFloor(const QString &id) const
{
    for (const auto &floor : floors)
        if (floor.id == id) return true;
    return false;
}

QString PhysicalMap::addFloor(const QString &name)
{
    const auto normalized = name.trimmed();
    if (normalized.isEmpty() || normalized.size() > 100 || floors.size() >= MaximumFloors) return {};
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    floors.append({id, normalized});
    return id;
}

bool PhysicalMap::renameFloor(const QString &id, const QString &name)
{
    const auto normalized = name.trimmed();
    if (normalized.isEmpty() || normalized.size() > 100) return false;
    for (auto &floor : floors)
        if (floor.id == id) { floor.name = normalized; return true; }
    return false;
}

bool PhysicalMap::removeFloor(const QString &id)
{
    for (qsizetype i = 0; i < floors.size(); ++i) {
        if (floors.at(i).id != id) continue;
        floors.removeAt(i);
        for (auto it = placements.begin(); it != placements.end();)
            if (it.value().floorId == id) it = placements.erase(it); else ++it;
        return true;
    }
    return false;
}

bool PhysicalMap::place(const Device &device, const QString &floorId, QPointF position, const QString &room)
{
    const auto key = NetworkSecurityModel::identity(device);
    if (key.isEmpty() || !hasFloor(floorId) || !validPosition(position) || room.size() > 100
        || (!placements.contains(key) && placements.size() >= MaximumPlacements)) return false;
    placements.insert(key, {floorId, position, room.trimmed()});
    return true;
}

bool PhysicalMap::unplace(const Device &device)
{
    return placements.remove(NetworkSecurityModel::identity(device)) > 0;
}

std::optional<PhysicalPlacement> PhysicalMap::location(const Device &device) const
{
    const auto it = placements.constFind(NetworkSecurityModel::identity(device));
    return it == placements.cend() ? std::nullopt : std::optional<PhysicalPlacement>(it.value());
}

QJsonObject PhysicalMap::toJson() const
{
    QJsonArray floorArray, placementArray;
    for (const auto &floor : floors) floorArray.append(QJsonObject{{"id",floor.id},{"name",floor.name}});
    for (auto it = placements.cbegin(); it != placements.cend(); ++it)
        placementArray.append(QJsonObject{{"mac",it.key()},{"floor",it->floorId},{"x",it->position.x()},
            {"y",it->position.y()},{"room",it->room}});
    return {{"schema",1},{"floors",floorArray},{"placements",placementArray}};
}

std::optional<PhysicalMap> PhysicalMap::fromJson(const QJsonObject &object)
{
    if (object.value("schema").toInt() != 1 || !object.value("floors").isArray()
        || !object.value("placements").isArray()) return std::nullopt;
    const auto floors = object.value("floors").toArray();
    const auto placements = object.value("placements").toArray();
    if (floors.size() > MaximumFloors || placements.size() > MaximumPlacements) return std::nullopt;
    PhysicalMap map;
    for (const auto &value : floors) {
        if (!value.isObject()) return std::nullopt;
        const auto floor = value.toObject();
        const auto id = floor.value("id").toString(), name = floor.value("name").toString().trimmed();
        if (!validId(id) || name.isEmpty() || name.size() > 100 || map.hasFloor(id)) return std::nullopt;
        map.floors.append({id,name});
    }
    for (const auto &value : placements) {
        if (!value.isObject()) return std::nullopt;
        const auto p = value.toObject();
        Device device; device.macAddress = p.value("mac").toString();
        const auto key = NetworkSecurityModel::identity(device);
        if (key.isEmpty() || map.placements.contains(key) || !p.value("x").isDouble() || !p.value("y").isDouble()
            || !map.place(device,p.value("floor").toString(),{p.value("x").toDouble(),p.value("y").toDouble()},
                p.value("room").toString())) return std::nullopt;
    }
    return map;
}
