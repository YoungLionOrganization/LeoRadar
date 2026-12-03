#pragma once

#include "device.h"
#include "scan_history.h"
#include <QSet>

// A logical address grouping, not a claim of physical network topology.
enum class MapStatusFilter { All, Reachable, Unknown };

struct NetworkMapGroup
{
    QHostAddress network;
    int prefixLength{24};
    QVector<Device> devices;
    QString cidr() const;
};

class NetworkMapModel
{
public:
    static QVector<NetworkMapGroup> groups(const QVector<Device> &devices,
                                           const QHostAddress &scope, int prefix,
                                           const QString &query = {},
                                           MapStatusFilter filter = MapStatusFilter::All);
    static bool matches(const Device &device, const QString &query, MapStatusFilter filter);
};

enum class MapPerformanceLayer { Off, Latency, Reachability, DetectionRate, PacketLoss, Traffic, Bandwidth, WifiSignal, LinkQuality };
enum class MapHeatLevel { Unknown, Good, Fair, Poor };

struct MapDetectionHistory {
    int scans{0};
    QMap<quint32, int> detections;
};

struct MapPerformanceReading {
    MapHeatLevel level{MapHeatLevel::Unknown};
    std::optional<double> value;
};

class NetworkPerformanceModel final
{
public:
    static MapDetectionHistory detectionHistory(const QVector<HistoryEntry> &entries,
        const QHostAddress &network, int prefix, int interfaceIndex);
    static MapPerformanceReading reading(const Device &device, MapPerformanceLayer layer,
        const MapDetectionHistory &history = {});
};

enum class MapReplayFilter { Seen, Added, Missing, Changed };

struct MapReplayChange {
    Device previous;
    Device current;
    bool ipChanged{false};
    bool hostnameChanged{false};
    bool reachabilityChanged{false};
    std::optional<double> latencyDeltaMs;
};

struct MapReplayFrame {
    bool comparable{false};
    QVector<Device> seen, added, missing;
    QMap<quint32, MapReplayChange> changed;
    int previousCount{0};
};

class NetworkTimeMachine final
{
public:
    static QVector<HistoryEntry> timeline(const QVector<HistoryEntry> &entries);
    static bool complete(const HistoryEntry &entry);
    static bool sameScope(const HistoryEntry &a, const HistoryEntry &b);
    static MapReplayFrame frame(const QVector<HistoryEntry> &timeline, int index);
    static QVector<Device> devices(const MapReplayFrame &frame, MapReplayFilter filter);
};

enum class MapDeviceKind { Unknown, Router, Switch, AccessPoint, Computer, Phone, Server, Printer, Camera, IoT, Television, VirtualMachine, Nas, Tablet };
enum class MapDeviceConfidence { Unknown, Low, Medium };
struct MapDeviceAssessment {
    MapDeviceKind kind{MapDeviceKind::Unknown};
    MapDeviceConfidence confidence{MapDeviceConfidence::Unknown};
    bool hostnameEvidence{false};
    bool vendorEvidence{false};
    bool localAddressEvidence{false};
    bool trusted{false};
    bool newlyObserved{false};
    bool addressReassigned{false};
    bool multipleAddresses{false};
};

class NetworkSecurityModel final
{
public:
    static QString identity(const Device &device);
    static MapDeviceAssessment classify(const Device &device, bool localAddress = false);
    static QMap<quint32, MapDeviceAssessment> assess(const QVector<Device> &devices,
        const QVector<Device> &baseline, bool hasBaseline, const QSet<QString> &trusted = {}, const QSet<QString> &localAddresses = {});
};
