#pragma once

#include "network_map.h"
#include "network_topology.h"
#include "physical_map.h"
#include "physical_location.h"
#include <QPixmap>
#include <QRectF>

#include <QMap>
#include <QSet>
#include <QStringList>
#include <QWidget>

class QComboBox;
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class QSlider;
class QToolButton;
class QProcess;

class NetworkMapPage final : public QWidget
{
    Q_OBJECT
public:
    explicit NetworkMapPage(QWidget *parent = nullptr, const QString &physicalStoragePath = {});
    ~NetworkMapPage() override;
    void setScope(const QHostAddress &network, int prefix, const QSet<QString> &localAddresses = {}, int interfaceIndex = 0);
    void setHistory(const QVector<HistoryEntry> &entries);
    void upsertDevice(const Device &device);
    void removeDevice(const QHostAddress &address);
    void clearDevices();
    void setScanning(bool scanning);
    void setScanEnabled(bool enabled);
    void retranslate();
    void selectAddress(const QString &ip);
    void selectLiveAddress(const QString &ip);
    QString selectedAddress() const { return m_selected; }
    int visibleDeviceCount() const { return m_visibleCount; }

signals:
    void openDeviceRequested(const QString &ip);
    void scanRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void scheduleUpdate();
    void rebuild();
    void updateDetails();
    void updateFilterIndicator();
    bool securityMode() const;
    bool physicalMode() const;
    bool topologyMode() const;
    void refreshTopologyNeighbors();
    bool measurementMode() const;
    void rebuildTopology(const QVector<NetworkMapGroup> &all,const QVector<NetworkMapGroup> &filtered,
        const QString &groupFilter,const QHostAddress &scope,int prefix);
    void loadPhysicalMap();
    void refreshAutomaticLocation();
    void configureRouterLocation();
    void showLocationDiagnostics();
    QString localLinkText(const QString &ip) const;
    void readRouterLocation();
    void finishRouterLocation(QProcess *process, bool success);
    QString locationSignalText(const QString &mac) const;
    void nextWirelessInterface();
    void finishWirelessRead(QProcess *process, bool success);
    bool savePhysicalMap(const PhysicalMap &map);
    void refreshFloors(const QString &preferred = {});
    void refreshPhysicalControls();
    void loadFloorImage();
    void addPhysicalFloor();
    void renamePhysicalFloor();
    void removePhysicalFloor();
    void importFloorImage();
    void editPhysicalRoom();
    void clearPhysicalPlacement();
    void dropPhysicalDevice(const QString &ip, QPointF center);
    void rebuildPhysical(const QVector<NetworkMapGroup> &groups, const QString &groupFilter, qsizetype total);
    QString physicalDirectory() const;
    QString currentFloor() const;
    void updateSecurityAssessments();
    void toggleTrust();
    void updatePerformanceLegend();
    void applyReplay();
    void updateReplayLabels();
    bool isReplay() const;
    void stopPlayback();
    MapPerformanceLayer performanceLayer() const;
    void fitMap();
    void updateZoomLabel();
    void exportView();
    void selectAdjacent(int direction);

    QHostAddress m_scope;
    int m_prefix{0};
    QSet<QString> m_localAddresses;
    int m_interfaceIndex{0};
    QVector<HistoryEntry> m_historyEntries;
    MapDetectionHistory m_detectionHistory;
    QVector<Device> m_liveSecurityBaseline;
    bool m_hasLiveSecurityBaseline{false};
    QString m_physicalStoragePath;
    PhysicalMap m_physical;
    QMap<QString, PhysicalEstimate> m_autoLocations;
    QMap<QString, PhysicalSignal> m_anchorSignals;
    QMap<QString,QVector<PhysicalRangeHint>> m_rangeHints;
    QMap<QString, WirelessAssociation> m_routerAssociations;
    QMap<QString, WirelessAssociation> m_localLinks;
    QMap<QString, WirelessAssociation> m_pendingLocalLinks;
    QString m_wirelessStatus;
    QString m_feedStatus;
    QString m_wirelessInterface;
    bool m_readingLink{false};
    int m_wirelessSucceeded{0};
    int m_wirelessFailed{0};
    QString m_routerTarget;
    QString m_routerStatus;
    QProcess *m_routerProcess{};
    quint64 m_routerGeneration{0};
    QMap<QString, int> m_stationSignals;
    QMap<QString, int> m_pendingSignals;
    QStringList m_wirelessInterfaces;
    QTimer *m_locationTimer{};
    QProcess *m_wirelessProcess{};
    int m_previousMode{0};
    TopologyGraph m_topology;
    QVector<TopologyNeighbor> m_topologyNeighbors;
    QProcess *m_topologyProcess{};
    QDateTime m_topologyMeasured;
    bool m_physicalWritable{true};
    QPixmap m_floorImage;
    QRectF m_floorRect;
    QWidget *m_physicalPanel{};
    QComboBox *m_floorSelector{};
    QToolButton *m_floorMenu{};
    QPushButton *m_locationDiagnostics{};
    QPushButton *m_addFloor{};
    QPushButton *m_room{};
    QPushButton *m_unplace{};
    QSet<QString> m_trusted;
    QMap<quint32, MapDeviceAssessment> m_security;
    QPushButton *m_trust{};
    MapDetectionHistory m_replayDetection;
    QVector<HistoryEntry> m_timeline;
    MapReplayFrame m_replayFrame;
    QMap<quint32, Device> m_replayDevices;
    QSet<quint32> m_replayAdded;
    QString m_replayId;
    QTimer *m_playback{};
    QSlider *m_timeSlider{};
    QComboBox *m_replayFilter{};
    QLabel *m_timeLabel{};
    QLabel *m_replaySummary{};
    QPushButton *m_play{};
    QPushButton *m_previous{};
    QPushButton *m_historyToggle{};
    QPushButton *m_filtersToggle{};
    QWidget *m_filterPanel{};
    QWidget *m_timePanel{};
    QWidget *m_detailsPanel{};
    QPushButton *m_next{};
    QMap<quint32, Device> m_devices;
    QString m_selected;
    QStringList m_visibleOrder;
    bool m_scanning{false};
    bool m_needsFit{true};
    int m_visibleCount{0};
    QTimer *m_timer{};
    QGraphicsScene *m_scene{};
    QGraphicsView *m_view{};
    QLineEdit *m_search{};
    QComboBox *m_status{};
    QComboBox *m_group{};
    QComboBox *m_performance{};
    QLabel *m_performanceLegend{};
    QLabel *m_count{};
    QLabel *m_scopeLabel{};
    QLabel *m_zoom{};
    QLabel *m_empty{};
    QLabel *m_details{};
    QPushButton *m_scan{};
    QPushButton *m_open{};
    QPushButton *m_copy{};
    int m_columns{0};
    bool m_rebuilding{false};
    bool m_focusSelection{false};
};
