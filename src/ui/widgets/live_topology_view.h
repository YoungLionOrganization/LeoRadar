#pragma once

#include "device.h"
#include "network_topology.h"
#include "topology_visual_options.h"
#include "topology_frame_pacer.h"

#include <QGraphicsView>
#include <QMap>
#include <QPointF>
#include <QTimer>
#include <QElapsedTimer>
#include <QPalette>
#include <QVector>

class QGraphicsEllipseItem;
class QGraphicsItemGroup;
class QGraphicsLineItem;
class QGraphicsPixmapItem;
class QGraphicsPathItem;
class QGraphicsScene;
class QGraphicsSimpleTextItem;
class QWheelEvent;
class QKeyEvent;
class QShowEvent;
class QHideEvent;
class QMouseEvent;
class QResizeEvent;

class LiveTopologyView final : public QGraphicsView
{
    Q_OBJECT

public:
    explicit LiveTopologyView(QWidget *parent = nullptr);
    ~LiveTopologyView() override;

    void setSnapshot(const QVector<Device> &devices, const QHostAddress &scope, int prefix,
                     int interfaceIndex, const QVector<TopologyRoute> &routes,
                     bool monitoringActive);
    void setAnimationEnabled(bool enabled);
    void setVisualOptions(TopologyVisualOptions options);
    TopologyVisualOptions visualOptions() const { return m_visual; }
    QString rendererStatus() const;
    bool gpuViewportActive() const { return m_gpuActive; }
    int animationTargetFps() const { return m_animationTimer.isActive()?m_pacer.target():0; }
    double displayRefreshRate() const;
    void setShowUnverified(bool enabled);
    void selectDevice(const QString &ip);
    QString selectedDevice() const;
    QString summary() const;
    void fitTopology();
    void retranslate();

signals:
    void deviceSelected(const QString &ip);

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void changeEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct NodeItems {
        QGraphicsItemGroup *group{};
        QGraphicsEllipseItem *circle{};
        QGraphicsSimpleTextItem *label{};
        QGraphicsSimpleTextItem *name{};
        QGraphicsPixmapItem *icon{};
        QGraphicsEllipseItem *statusDot{};
        QString iconId;
        QString iconColor;
        QString hostname;
        QString vendor;
        QString description;
        QVector<QPointF> linkSamples;
        bool styled{false};
        bool selectedStyle{false};
        bool reachable{false};
        QGraphicsEllipseItem *halo{};
        qint64 pulseStarted{-1};
    };

    void styleNode(NodeItems &node, bool force=false);
    void updateHub(const QString &label, const QString &tooltip);
    void updateNode(const Device &device, const QPointF &position);
    void updateEdge(const QString &ip, const QPointF &position, bool reachable);
    QPointF allocatePosition(const QString &ip);
    void refreshPalette();
    void refreshVisibility();
    void advanceAnimation();
    void updateAnimationState();
    void updateFrameBudget();
    void sampleFrameBudget(qint64 now);
    void stopMotion();
    QPointF visualPosition(const QPointF &base) const;
    void updateVisualGeometry();
    qreal radarExtent() const { return m_radarExtent; }
    void updateRadarGeometry();
    qreal orbitAngle() const;
    void updateRenderer();
    void useCpuViewport();

    QGraphicsScene *m_scene{};
    QGraphicsItemGroup *m_hub{};
    QGraphicsEllipseItem *m_hubCircle{};
    QGraphicsSimpleTextItem *m_hubLabel{};
    QGraphicsPixmapItem *m_hubIcon{};
    QString m_hubText;
    QMap<QString, NodeItems> m_nodes;
    QMap<QString, QGraphicsPathItem *> m_edges;
    QMap<QString, QPointF> m_positions;
    QTimer m_animationTimer;
    QElapsedTimer m_motionClock;
    QGraphicsPathItem *m_sweep{};
    QGraphicsEllipseItem *m_radarRing{};
    bool m_detailMotion{true};
    TopologyVisualOptions m_visual;
    qreal m_phase{0};
    qreal m_radarExtent{288};
    QVector<qreal> m_orbitRadii;
    QString m_hubIconColor;
    QPalette m_hubPalette;
    bool m_hubStyled{false};
    qint64 m_lastFrame{0};
    TopologyFramePacer m_pacer;
    qint64 m_sampleStart{0};
    int m_ticks{0},m_paints{0};
    double m_tickCost{0},m_paintCost{0};
    bool m_gpuActive{false};
    bool m_gpuPending{false};
    bool m_gpuFailed{false};
    quint64 m_rendererGeneration{0};
    QHostAddress m_scope;
    int m_prefix{-1};
    int m_interfaceIndex{0};
    quint64 m_nextSlot{0};
    qreal m_dashOffset{0.0};
    bool m_monitoringActive{false};
    bool m_animationEnabled{true};
    bool m_showUnverified{true};
    bool m_userZoomed{false};
    bool m_hasSnapshot{false};
    bool m_fitting{false};
    bool m_panning{false};
    QPoint m_lastPanPosition;
    QString m_selected;
    QString m_summary;
    QVector<Device> m_lastDevices;
    QVector<TopologyRoute> m_lastRoutes;
};
