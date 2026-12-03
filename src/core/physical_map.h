#pragma once

#include "device.h"
#include <QJsonObject>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QMap>

struct PhysicalFloor {
    QString id;
    QString name;
};

struct PhysicalPlacement {
    QString floorId;
    QPointF position; // normalized, independent of image resolution
    QString room;
};

class PhysicalMap final
{
public:
    static constexpr int MaximumFloors = 32;
    static constexpr int MaximumPlacements = 4096;
    QVector<PhysicalFloor> floors;
    QMap<QString, PhysicalPlacement> placements; // valid MAC, never an IP alone
    QString addFloor(const QString &name);
    bool renameFloor(const QString &id, const QString &name);
    bool removeFloor(const QString &id);
    bool place(const Device &device, const QString &floorId, QPointF position, const QString &room = {});
    bool unplace(const Device &device);
    std::optional<PhysicalPlacement> location(const Device &device) const;
    QJsonObject toJson() const;
    static std::optional<PhysicalMap> fromJson(const QJsonObject &object);
    bool hasFloor(const QString &id) const;
};
