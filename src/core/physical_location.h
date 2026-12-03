#pragma once
#include "physical_map.h"
#include <QByteArray>
#include <QDateTime>

struct PhysicalEstimate {
    QString floorId;
    QPointF position;
    double residualMeters{};
    int anchors{};
};

struct PhysicalSignal {
    QString anchor;
    int dbm{};
    int anchors{};
};

struct PhysicalRangeHint {
    QString floorId;
    QPointF anchor;
    QPointF normalizedRadius;
    double meters{};
    bool rssiDerived{};
};

class PhysicalLocation final
{
public:
    // Input is calibrated ranges or explicitly calibrated RSSI from external hardware, never ping RTT.
    // An estimate is accepted only from fresh, distinct, non-collinear anchors.
    static QMap<QString, PhysicalEstimate> estimates(const QJsonObject &feed,
        const PhysicalMap &layout, const QDateTime &now);
    // Uncalibrated signals are useful association evidence, not coordinates.
    static QMap<QString, PhysicalSignal> signalEvidence(const QJsonObject &feed,
        const PhysicalMap &layout, const QDateTime &now);
    static QMap<QString,QVector<PhysicalRangeHint>> rangeHints(const QJsonObject &feed,
        const PhysicalMap &layout,const QDateTime &now);
    // Linux iw station dump: only real driver-reported peer RSSI.
    static QMap<QString, int> stationSignals(const QByteArray &output);
};
