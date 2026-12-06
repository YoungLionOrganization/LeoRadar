#include "live_topology_view.h"
#include "younglion_icons.h"
#include "network_map.h"
#include <QGraphicsPixmapItem>
#include <QFontMetricsF>
#include <QRadialGradient>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include <QPaintEvent>
#include <QSet>
#ifdef LEORADAR_HAS_OPENGL_VIEWPORT
#include <QOpenGLWidget>
#include <QOpenGLContext>
#include <QOffscreenSurface>
#include <QSurfaceFormat>
#include <QPointer>
#endif

#include <QGraphicsEllipseItem>
#include <QGraphicsItemGroup>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QConicalGradient>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QPainter>
#include <QNetworkInterface>
#include <QFrame>
#include <QStringList>
#include <QEvent>
#include <QCoreApplication>
#include <QLocale>
#include <QScrollBar>
#include <QLineF>
#include <cmath>
#include <QPalette>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QShowEvent>
#include <QResizeEvent>
#include <QHideEvent>
#include <QMouseEvent>
#include <QtMath>
#include <algorithm>

namespace {
QString trTopology(const char *text) { return QCoreApplication::translate("LeoRadar", text); }

constexpr qreal HubRadius = 78.0;
constexpr qreal NodeRadius = 54.0;
constexpr qreal BaseOrbit = 220.0;
constexpr qreal OrbitStep = 148.0;
constexpr int DetailedMotionLimit = 160;
constexpr qreal SweepRadius = 155.0;
constexpr qint64 PulseDurationMs = 650;
constexpr int LinkSampleCount = 33;
constexpr int RichNeuralLimit = 48;

QPointF sampledPoint(const QVector<QPointF> &samples,qreal fraction)
{
    if (samples.isEmpty()) return {};
    const qreal index=qBound(qreal(0),fraction,qreal(1))*(samples.size()-1);
    const int left=qFloor(index);
    const int right=qMin(left+1,int(samples.size()-1));
    return samples[left]+(samples[right]-samples[left])*(index-left);
}

// Fixed decorative lattice: computed once, independent of network edges.
const QPainterPath &neuralLattice()
{
    static const QPainterPath path=[] {
        QPainterPath p;
        constexpr qreal radius=32;
        const qreal height=qSqrt(qreal(3))*radius;
        for(int x=-13;x<=13;++x) for(int y=-13;y<=13;++y) {
            const QPointF center(x*radius*1.5,(y+(qAbs(x)%2)*0.5)*height);
            for(int k=0;k<6;++k) {
                const qreal angle=k*1.0471975511965976;
                const QPointF point=center+QPointF(qCos(angle),qSin(angle))*radius;
                if(k==0)p.moveTo(point);else p.lineTo(point);
            }
            p.closeSubpath();
        }
        return p;
    }();
    return path;
}

QColor mixed(const QColor &a,const QColor &b,qreal amount)
{
    return QColor::fromRgbF(a.redF()*(1-amount)+b.redF()*amount,
        a.greenF()*(1-amount)+b.greenF()*amount,a.blueF()*(1-amount)+b.blueF()*amount);
}

// Use palette-relative colors, preserving the Light/System themes while
// lifting dark canvas, surfaces, and borders independently of effect strength.
bool darkCanvas(const QPalette &p) { return p.color(QPalette::Base).lightness()<128; }
QColor topologyBase(const QPalette &p)
{
    return darkCanvas(p)?mixed(p.color(QPalette::Base),QColor("#354052"),0.45)
                        :mixed(p.color(QPalette::Base),QColor("#F5E9D0"),0.16);
}
QColor topologyGold(const QPalette &p)
{
    return darkCanvas(p)?mixed(p.color(QPalette::Highlight),QColor("#FFD978"),0.58)
                        :mixed(p.color(QPalette::Highlight),QColor("#8F6416"),0.30);
}
QColor topologyMuted(const QPalette &p)
{
    return mixed(topologyBase(p),p.color(QPalette::Text),darkCanvas(p)?0.59:0.49);
}
QColor topologyText(const QPalette &p)
{
    return darkCanvas(p)?mixed(p.color(QPalette::Text),QColor("#FFF5E0"),0.40)
                        :p.color(QPalette::Text);
}

QString deviceIcon(const Device &device)
{
    using K=MapDeviceKind;
    switch (NetworkSecurityModel::classify(device).kind) {
    case K::Router: case K::Switch: case K::AccessPoint: return "network/router";
    case K::Phone: return "devices/smartphone";
    case K::Tablet: return "devices/tablet";
    case K::Printer: return "devices/printer";
    case K::Camera: return "devices/camera";
    case K::IoT: return "devices/plug";
    case K::Computer: case K::Television: case K::Server: case K::Nas: case K::VirtualMachine: return "devices/desktop";
    case K::Unknown: return "network/signal";
    }
    return "network/signal";
}

QString deviceDescription(const Device &device)
{
    QStringList lines{device.address.toString()};
    if (!device.hostname.isEmpty()) lines.append(device.hostname);
    if (!device.macAddress.isEmpty()) lines.append(trTopology("MAC: %1").arg(device.macAddress));
    lines.append(device.reachability == DeviceReachability::Reachable
        ? trTopology("Erişilebilir")
        : trTopology("Şu anda doğrulanmadı"));
    if (device.notObservedInLatestScan)
        lines.append(trTopology("Son tamamlanan taramada gözlemlenmedi"));
    return lines.join(QLatin1Char('\n'));
}
}

LiveTopologyView::LiveTopologyView(QWidget *parent)
    : QGraphicsView(parent),
      m_scene(new QGraphicsScene(this)),
      m_hub(new QGraphicsItemGroup)
{
    setObjectName(QStringLiteral("LiveTopologyView"));
    setScene(m_scene);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    setDragMode(QGraphicsView::NoDrag);
    setFocusPolicy(Qt::StrongFocus);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setFrameShape(QFrame::NoFrame);
    setMinimumHeight(250);
    setAccessibleName(trTopology("Canlı ağ topolojisi"));
    setAccessibleDescription(trTopology("Cihaz seçmek için ok tuşlarını kullanın. Düz çizgili bağlantılar erişilebilir, soluk kesikli bağlantılar doğrulanmamış cihazları gösterir."));
    m_scene->setSceneRect(-640, -520, 1280, 1040);
    m_hubCircle = new QGraphicsEllipseItem(-HubRadius, -HubRadius,
                                            HubRadius * 2, HubRadius * 2);
    m_hubLabel = new QGraphicsSimpleTextItem;
    m_hub->addToGroup(m_hubCircle);
    m_hub->addToGroup(m_hubLabel);
    m_hubIcon=new QGraphicsPixmapItem;
    m_hub->addToGroup(m_hubIcon);
    m_hub->setPos(0, 0);
    m_hub->setZValue(2);
    m_scene->addItem(m_hub);
    QPainterPath wedge;
    wedge.moveTo(0, 0);
    wedge.arcTo(QRectF(-SweepRadius,-SweepRadius,SweepRadius*2,SweepRadius*2),0,52);
    wedge.closeSubpath();
    m_sweep = m_scene->addPath(wedge, QPen(Qt::NoPen));
    m_sweep->setZValue(-3);
    m_sweep->setData(10, QStringLiteral("radar-sweep"));
    m_sweep->setAcceptedMouseButtons(Qt::NoButton);
    m_sweep->hide();
    m_radarRing = m_scene->addEllipse(-SweepRadius,-SweepRadius,SweepRadius*2,SweepRadius*2);
    m_radarRing->setZValue(-3);
    m_radarRing->setAcceptedMouseButtons(Qt::NoButton);
    m_radarRing->hide();
    m_motionClock.start();
    connect(m_scene, &QGraphicsScene::selectionChanged, this, [this] {
        QString selected;
        for (auto *item : m_scene->selectedItems()) {
            const QString value = item->data(0).toString();
            if (!value.isEmpty()) { selected = value; break; }
        }
        if (m_selected == selected) return;
        const auto previous=m_selected;
        m_selected = selected;
        if (auto it=m_nodes.find(previous);it!=m_nodes.end()) styleNode(it.value());
        if (auto it=m_nodes.find(selected);it!=m_nodes.end()) styleNode(it.value());
        emit deviceSelected(m_selected);
    });
    m_animationTimer.setInterval(33);
    m_animationTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_animationTimer, &QTimer::timeout, this, &LiveTopologyView::advanceAnimation);
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        if (!m_fitting) m_userZoomed = true;
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        if (!m_fitting) m_userZoomed = true;
    });
    refreshPalette();
    updateHub(trTopology("Ağ geçidi bulunamadı\nKapsam merkezi"),
              trTopology("Seçili arayüz için kullanılabilir varsayılan ağ geçidi bulunamadı. Bu bir yönlendirici değil, tarafsız kapsam merkezidir."));
}

LiveTopologyView::~LiveTopologyView()
{
    m_animationTimer.stop();
    // QGraphicsScene is a QObject child and is destroyed after this class's
    // members. Disconnect callbacks before derived members begin teardown.
    if (m_scene)
        disconnect(m_scene, nullptr, this, nullptr);
}

void LiveTopologyView::setSnapshot(const QVector<Device> &devices, const QHostAddress &scope,
                                   int prefix, int interfaceIndex,
                                   const QVector<TopologyRoute> &routes,
                                   bool monitoringActive)
{
    m_lastDevices = devices;
    m_lastRoutes = routes;
    const bool scopeChanged = m_scope != scope || m_prefix != prefix
        || m_interfaceIndex != interfaceIndex;
    bool addedNode = false;
    bool geometryChanged = scopeChanged || !m_hasSnapshot;
    if (scopeChanged) {
        m_scope = scope;
        m_prefix = prefix;
        m_interfaceIndex = interfaceIndex;
        m_nextSlot = 0;
        m_phase=0;
        m_positions.clear();
        m_selected.clear();
        for (auto *edge : m_edges) { m_scene->removeItem(edge); delete edge; }
        m_edges.clear();
        for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
            m_scene->removeItem(it->group);
            delete it->group;
        }
        m_nodes.clear();
        m_userZoomed = false;
    }

    QVector<TopologyRoute> matchingRoutes;
    const auto iface=QNetworkInterface::interfaceFromIndex(interfaceIndex);
    if (scope.protocol() == QAbstractSocket::IPv4Protocol && prefix >= 0 && prefix <= 32) {
        for (const auto &route : routes) {
            if (interfaceIndex <= 0) continue;
            if (route.interfaceName.isEmpty() || !route.gateway.isInSubnet(scope, prefix))
                continue;
            if (interfaceIndex > 0) {
                if (!iface.isValid() || route.interfaceName != iface.name()) continue;
            }
            matchingRoutes.append(route);
        }
    }
    std::sort(matchingRoutes.begin(), matchingRoutes.end(), [](const auto &a, const auto &b) {
        return a.metric < b.metric;
    });
    QStringList gateways;
    for (const auto &route : matchingRoutes) {
        const auto ip = route.gateway.toString();
        if (!gateways.contains(ip)) gateways.append(ip);
    }
    QString hubLabel;
    QString hubTip;
    if (gateways.size() == 1) {
        hubLabel = trTopology("Yönlendirici / ağ geçidi\n%1").arg(gateways.first());
        hubTip = trTopology("Ağ geçidi seçili arayüzün varsayılan rotasından belirlendi. Çizgiler fiziksel bağlantı kanıtı değil, mantıksal izleme ilişkileridir.");
    } else if (gateways.size() > 1) {
        hubLabel = trTopology("Birden fazla ağ geçidi\n%1 rota").arg(QLocale().toString(qlonglong(gateways.size())));
        hubTip = trTopology("Bu kapsamda birden fazla kullanılabilir ağ geçidi rotası var. Merkez tek bir fiziksel yönlendiriciyi değil izleme kapsamını temsil eder.");
    } else {
        hubLabel = trTopology("Ağ geçidi bulunamadı\nKapsam merkezi");
        hubTip = trTopology("Seçili arayüz için kullanılabilir varsayılan ağ geçidi bulunamadı. Bu bir yönlendirici değil, tarafsız kapsam merkezidir.");
    }
    const QRectF previousHubBounds = m_hub->boundingRect();
    updateHub(hubLabel, hubTip);
    geometryChanged = geometryChanged || previousHubBounds != m_hub->boundingRect();

    QMap<QString, Device> current;
    for (const auto &device : devices) {
        if (scope.protocol() != QAbstractSocket::IPv4Protocol || prefix < 0 || prefix > 32)
            continue;
        if (device.address.protocol() != QAbstractSocket::IPv4Protocol
            || !device.address.isInSubnet(scope, prefix)) continue;
        const auto ip = device.address.toString();
        if (gateways.size() == 1 && ip == gateways.first()) continue;
        current.insert(ip, device);
    }

    for (auto it = m_nodes.begin(); it != m_nodes.end();) {
        if (!current.contains(it.key())) {
            if (m_selected == it.key()) m_selected.clear();
            if (m_edges.contains(it.key())) {
                auto *edge = m_edges.take(it.key());
                m_scene->removeItem(edge);
                delete edge;
            }
            m_positions.remove(it.key());
            geometryChanged = true;
            m_scene->removeItem(it->group);
            delete it->group;
            it = m_nodes.erase(it);
        } else {
            ++it;
        }
    }

    m_monitoringActive = monitoringActive;
    // Hard cap even when adaptive performance is disabled.
    m_detailMotion = current.size() <= (m_visual.adaptive?DetailedMotionLimit:320);
    int reachable = 0;
    int unverified = 0;
    for (auto it = current.cbegin(); it != current.cend(); ++it) {
        const auto ip = it.key();
        const bool online = it->reachability == DeviceReachability::Reachable;
        online ? ++reachable : ++unverified;
        if (!m_positions.contains(ip)) { m_positions.insert(ip, allocatePosition(ip)); addedNode = true; }
        const QRectF previousNodeBounds = m_nodes.contains(ip)
            ? m_nodes.value(ip).group->boundingRect() : QRectF();
        updateNode(it.value(), visualPosition(m_positions.value(ip)));
        geometryChanged = geometryChanged
            || previousNodeBounds != m_nodes.value(ip).group->boundingRect();
    }
    m_summary = current.isEmpty()
        ? trTopology("Bu kapsamda cihaz bulunamadı")
        : trTopology("%1 cihaz · %2 erişilebilir · %3 doğrulanmadı")
              .arg(current.size()).arg(reachable).arg(unverified);
    if (geometryChanged) {
        updateRadarGeometry();
        qreal radius=HubRadius;
        for (const auto &pos:m_positions) radius=qMax(radius,QLineF(QPointF(),pos).length()+NodeRadius+32);
        m_scene->setSceneRect(-radius-70,-radius-70,2*(radius+70),2*(radius+70));
    }
    updateAnimationState();
    refreshVisibility();
    if (!m_userZoomed && (scopeChanged || !m_hasSnapshot || addedNode)) fitTopology();
    m_hasSnapshot = true;
}

void LiveTopologyView::setAnimationEnabled(bool enabled)
{
    if (m_animationEnabled == enabled) return;
    m_animationEnabled = enabled;
    for (auto it=m_nodes.cbegin();it!=m_nodes.cend();++it)
        updateEdge(it.key(),it->group->pos(),it->reachable);
    updateAnimationState();
}

void LiveTopologyView::setVisualOptions(TopologyVisualOptions options)
{
    options.normalize();
    if (options.renderer!=m_visual.renderer) m_gpuFailed=false;
    m_visual=options;
    m_detailMotion=m_nodes.size()<=(m_visual.adaptive?DetailedMotionLimit:320);
    refreshPalette();
    updateVisualGeometry();
    updateRenderer();
    updateAnimationState();
    viewport()->update();
}

void LiveTopologyView::setShowUnverified(bool enabled)
{
    if (m_showUnverified == enabled) return;
    m_showUnverified = enabled;
    refreshVisibility();
    updateVisualGeometry();
    viewport()->update();
}

void LiveTopologyView::selectDevice(const QString &ip)
{
    if (m_selected == ip) return;
    m_scene->clearSelection();
    if (m_nodes.contains(ip)) m_nodes.value(ip).group->setSelected(true);
}

QString LiveTopologyView::selectedDevice() const { return m_selected; }

void LiveTopologyView::retranslate()
{
    setAccessibleName(trTopology("Canlı ağ topolojisi"));
    setAccessibleDescription(trTopology("Cihaz seçmek için ok tuşlarını kullanın. Düz çizgili bağlantılar erişilebilir, soluk kesikli bağlantılar doğrulanmamış cihazları gösterir."));
    for (auto *edge : m_edges) edge->setToolTip(trTopology("Mantıksal izleme ilişkisi · Fiziksel bağlantı değil"));
    setSnapshot(m_lastDevices, m_scope, m_prefix, m_interfaceIndex, m_lastRoutes, m_monitoringActive);
}
QString LiveTopologyView::summary() const { return m_summary; }

void LiveTopologyView::fitTopology()
{
    if (!m_hub) return;
    m_fitting = true;
    fitInView(m_scene->sceneRect(),
              Qt::KeepAspectRatio);
    m_fitting = false;
    m_userZoomed = false;
}

void LiveTopologyView::wheelEvent(QWheelEvent *event)
{
    const qreal factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    scale(factor, factor);
    m_userZoomed = true;
    event->accept();
}

void LiveTopologyView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Left
        || event->key() == Qt::Key_Down || event->key() == Qt::Key_Right) {
        QStringList addresses;
        for (auto it = m_nodes.cbegin(); it != m_nodes.cend(); ++it) {
            if (it->reachable || m_showUnverified)
                addresses.append(it.key());
        }
        if (addresses.isEmpty()) return;
        const int current = addresses.indexOf(m_selected);
        const bool forward = event->key() == Qt::Key_Down || event->key() == Qt::Key_Right;
        const int next = current < 0 ? 0
            : (current + (forward ? 1 : addresses.size() - 1)) % addresses.size();
        selectDevice(addresses.at(next));
        if (m_nodes.contains(m_selected)) {
            ensureVisible(m_nodes.value(m_selected).group, 40, 40);
        }
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

void LiveTopologyView::showEvent(QShowEvent *event)
{
    QGraphicsView::showEvent(event);
    // Delay viewport replacement until the show event has completed.
    QTimer::singleShot(0,this,[this] { updateRenderer(); });
    updateAnimationState();
}

void LiveTopologyView::hideEvent(QHideEvent *event)
{
    stopMotion();
    QGraphicsView::hideEvent(event);
}

void LiveTopologyView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_hasSnapshot && !m_userZoomed)
        fitTopology();
}

void LiveTopologyView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_lastPanPosition = event->position().toPoint();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void LiveTopologyView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPoint current = event->position().toPoint();
        const QPoint delta = current - m_lastPanPosition;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        m_lastPanPosition = current;
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void LiveTopologyView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_panning && event->button() == Qt::MiddleButton) {
        m_panning = false;
        unsetCursor();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void LiveTopologyView::changeEvent(QEvent *event)
{
    QGraphicsView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)
        refreshPalette();
}

QPointF LiveTopologyView::allocatePosition(const QString &ip)
{
    Q_UNUSED(ip);
    quint64 slot=m_nextSlot++;
    for (int ring=0;;++ring) {
        const qreal radius=BaseOrbit+ring*OrbitStep;
        const int capacity=qMax(1,qFloor(2*3.14159265358979323846*radius/138.0));
        if (slot<quint64(capacity)) {
            const qreal angle=2*3.14159265358979323846*(qreal(slot)/capacity+0.5*(ring%2)/capacity)-3.14159265358979323846/2;
            return {qCos(angle)*radius,qSin(angle)*radius};
        }
        slot-=quint64(capacity);
    }
}

void LiveTopologyView::updateHub(const QString &label, const QString &tooltip)
{
    QFont hubFont=font();hubFont.setPointSizeF(9);
    const auto p=palette();
    if (m_hubStyled && m_hubText==label && m_hub->toolTip()==tooltip
        && m_hubLabel->font()==hubFont && m_hubPalette==p) return;
    m_hubStyled=true;m_hubPalette=p;m_hubText=label;
    m_hubLabel->setFont(hubFont);
    QStringList lines=label.split(QLatin1Char('\n'));
    for (auto &line:lines) line=QFontMetricsF(hubFont).elidedText(line,Qt::ElideRight,126);
    m_hubLabel->setText(lines.join(QLatin1Char('\n')));
    const auto bounds=m_hubLabel->boundingRect();
    m_hubLabel->setPos(-bounds.width()/2,1);
    m_hub->setToolTip(tooltip);
    const auto accent=topologyGold(p);
    const auto base=topologyBase(p);
    QRadialGradient fill(QPointF(-20,-24),HubRadius*1.6);
    fill.setColorAt(0,mixed(base,accent,darkCanvas(p)?0.36:0.16));
    fill.setColorAt(1,mixed(base,accent,0.13));
    m_hubCircle->setBrush(fill);
    m_hubCircle->setPen(QPen(accent,2.8));
    m_hubLabel->setBrush(topologyText(p));
    if (m_hubIconColor!=accent.name()) {
        m_hubIconColor=accent.name();
        m_hubIcon->setPixmap(youngLionIcon("network/router",accent).pixmap(24,24));
        m_hubIcon->setPos(-12,-34);
    }
}

void LiveTopologyView::updateNode(const Device &device, const QPointF &position)
{
    const auto ip = device.address.toString();
    auto it = m_nodes.find(ip);
    const bool newlyAdded = it == m_nodes.end();
    if (newlyAdded) {
        NodeItems node;
        node.group = new QGraphicsItemGroup;
        node.circle = new QGraphicsEllipseItem(-NodeRadius, -NodeRadius,
                                                NodeRadius * 2, NodeRadius * 2);
        node.label = new QGraphicsSimpleTextItem;
        node.name = new QGraphicsSimpleTextItem;
        node.icon = new QGraphicsPixmapItem;
        node.statusDot = new QGraphicsEllipseItem(30,-38,12,12);
        QFont nodeFont = font();
        nodeFont.setPointSizeF(8.5);
        node.label->setFont(nodeFont);
        node.group->addToGroup(node.circle);
        node.group->addToGroup(node.label);
        node.group->addToGroup(node.name);
        node.group->addToGroup(node.icon);
        node.group->addToGroup(node.statusDot);
        QFont nameFont=font();nameFont.setPointSizeF(7.5);node.name->setFont(nameFont);
        node.group->setFlag(QGraphicsItem::ItemIsSelectable, true);
        node.group->setFlag(QGraphicsItem::ItemIsFocusable, true);
        node.group->setData(0, ip);
        node.group->setZValue(1);
        m_scene->addItem(node.group);
        it = m_nodes.insert(ip, node);
    }
    const bool online = device.reachability == DeviceReachability::Reachable;
    const bool changed = newlyAdded || it->reachable != online;
    it->reachable = online;
    if (m_visual.style!=TopologyStyle::Classic && m_visual.glow && m_detailMotion && m_monitoringActive && m_animationEnabled && isVisible() && changed) {
        if (!it->halo) {
            it->halo = new QGraphicsEllipseItem(-NodeRadius-5,-NodeRadius-5,(NodeRadius+5)*2,(NodeRadius+5)*2,it->group);
            it->halo->setZValue(-1);
            it->halo->setAcceptedMouseButtons(Qt::NoButton);
            it->halo->setBrush(Qt::NoBrush);
            it->halo->setData(10, QStringLiteral("device-pulse"));
        }
        QPen haloPen(online ? topologyGold(palette()) : topologyMuted(palette()), 2.4);
        haloPen.setCosmetic(true);
        it->halo->setPen(haloPen);
        it->halo->setScale(1.0);
        it->halo->setOpacity(0.85);
        it->halo->show();
        it->pulseStarted = m_motionClock.elapsed();
    } else if ((!m_detailMotion || !m_visual.glow || m_visual.style==TopologyStyle::Classic) && it->halo) {
        it->halo->hide();
        it->pulseStarted = -1;
    }
    it->group->setPos(position);
    const auto description=deviceDescription(device);
    if (description!=it->description) {it->description=description;it->group->setToolTip(description);}
    const bool metadataChanged=newlyAdded || it->hostname!=device.hostname || it->vendor!=device.vendor;
    if (metadataChanged) {
        it->hostname=device.hostname;it->vendor=device.vendor;it->iconId=deviceIcon(device);
    }
    if (newlyAdded) {
    it->label->setText(ip);
    // Preserve the entire IPv4 address inside the shared circle, even at large font scales.
    it->label->setScale(1);
    const auto bounds=it->label->boundingRect();
    const qreal scale=qMin(qreal(1),qreal(98)/qMax(qreal(1),bounds.width()));
    it->label->setScale(scale);
    it->label->setPos(-bounds.width()*scale/2,3);
    }
    if (metadataChanged) {
    const auto displayName=device.hostname.section(QLatin1Char('.'),0,0);
    it->name->setText(QFontMetricsF(it->name->font()).elidedText(displayName,Qt::ElideRight,82));
    it->name->setPos(-it->name->boundingRect().width()/2,20);
    it->name->setVisible(!displayName.isEmpty());
    }
    styleNode(it.value(),changed || metadataChanged);
    updateEdge(ip, position, online);
}

void LiveTopologyView::styleNode(NodeItems &node,bool force)
{
    const bool selected=node.group->isSelected();
    if (!force && node.styled && node.selectedStyle==selected) return;
    node.styled=true;node.selectedStyle=selected;
    const auto p=palette();
    const auto accent=node.reachable?topologyGold(p):topologyMuted(p);
    const auto base=topologyBase(p);
    QRadialGradient fill(QPointF(-18,-20),NodeRadius*1.5);
    fill.setColorAt(0,mixed(base,accent,node.reachable?(darkCanvas(p)?0.30:0.12):0.15));
    fill.setColorAt(1,mixed(base,accent,node.reachable?0.10:0.05));
    node.circle->setBrush(fill);
    QPen border(node.group->isSelected()?topologyText(p):accent,node.group->isSelected()?3.5:2.1,
        node.reachable?Qt::SolidLine:Qt::DashLine);
    border.setCosmetic(true);
    node.circle->setPen(border);
    node.label->setBrush(topologyText(p));
    node.name->setBrush(mixed(topologyText(p),base,0.15));
    node.statusDot->setPen(QPen(base,1.5));
    node.statusDot->setBrush(node.reachable?accent:base);
    if (!node.reachable) node.statusDot->setPen(QPen(accent,1.5));
    const QString key=node.iconId+accent.name();
    if (key!=node.iconColor) {
        node.icon->setPixmap(youngLionIcon(node.iconId,accent).pixmap(24,24));
        node.icon->setPos(-12,-30);
        node.iconColor=key;
    }
}

void LiveTopologyView::updateEdge(const QString &ip, const QPointF &position, bool reachable)
{
    auto *edge = m_edges.value(ip, nullptr);
    if (!edge) {
        edge = m_scene->addPath(QPainterPath());
        edge->setZValue(-1);
        edge->setToolTip(trTopology("Mantıksal izleme ilişkisi · Fiziksel bağlantı değil"));
        m_edges.insert(ip, edge);
    }
    // Paths are built in the stable layout coordinate system. Orbit motion
    // rotates them without rebuilding cubic geometry or pens per frame.
    const QPointF base=m_positions.value(ip,position);
    QPainterPath path(QPointF(0,0));
    if (m_visual.style==TopologyStyle::NeuralMesh) {
        const QPointF normal(-base.y(),base.x());
        // Two smooth bends form one continuous logical spoke, not a second link.
        const QPointF middle=base*0.52+normal*0.15;
        path.cubicTo(base*0.20-normal*0.08,middle-base*0.16,middle);
        path.cubicTo(middle+base*0.16,base*0.87+normal*0.04,base);
    } else if (m_visual.style==TopologyStyle::AuroraDepth) {
        const QPointF normal(-base.y(),base.x());
        path.quadTo(base*0.52+normal*0.13,base);
    } else path.lineTo(base);
    if (edge->path()!=path) {
        edge->setPath(path);
        if (auto node=m_nodes.find(ip);node!=m_nodes.end()) {
            node->linkSamples.clear();
            // Avoid per-frame Bezier evaluation and bound memory on large graphs.
            node->linkSamples.reserve(LinkSampleCount);
            for (int i=0;i<LinkSampleCount;++i)
                node->linkSamples.append(path.pointAtPercent(qreal(i)/(LinkSampleCount-1)));
        }
    }
    edge->setRotation(orbitAngle()*180.0/3.14159265358979323846);
    QPen pen(reachable ? topologyGold(palette())
                       : topologyMuted(palette()),
             reachable ? 2.5 : 1.5,
             reachable ? Qt::SolidLine : Qt::DashLine);
    pen.setCosmetic(true);
    if (reachable && m_visual.style!=TopologyStyle::Classic && m_visual.style!=TopologyStyle::NeuralMesh
        && m_visual.animatedLinks && m_monitoringActive && m_animationEnabled && m_detailMotion)
        pen.setDashPattern({5,4});
    if (pen.style()==Qt::CustomDashLine) pen.setDashOffset(m_dashOffset);
    auto edgeColor=pen.color();
    edgeColor.setAlpha(reachable?245:155);
    pen.setColor(edgeColor);
    if (edge->pen()!=pen) edge->setPen(pen);
}

void LiveTopologyView::refreshPalette()
{
    updateHub(m_hubText, m_hub->toolTip());
    auto color = topologyGold(palette());
    QConicalGradient gradient(QPointF(0,0),0);
    auto strong=color; strong.setAlpha(qRound(155*m_visual.intensity/100.0));
    auto clear=color; clear.setAlpha(0);
    gradient.setColorAt(0,strong); gradient.setColorAt(52.0/360.0,clear); gradient.setColorAt(1,clear);
    m_sweep->setBrush(gradient);
    color.setAlpha(qRound(210*m_visual.intensity/100.0));
    QPen ringPen(color,1.6); ringPen.setCosmetic(true);
    m_radarRing->setPen(ringPen);
    m_radarRing->setBrush(Qt::NoBrush);
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        styleNode(it.value(),true);
        updateEdge(it.key(),it->group->pos(),it->reachable);
    }
}

void LiveTopologyView::refreshVisibility()
{
    for (auto it = m_nodes.begin(); it != m_nodes.end(); ++it) {
        const bool visible = it->reachable || m_showUnverified;
        it->group->setVisible(visible);
        if (auto *edge = m_edges.value(it.key(), nullptr)) edge->setVisible(visible);
    }
}

qreal LiveTopologyView::orbitAngle() const
{
    if (!m_visual.orbit || !m_detailMotion || !m_animationEnabled
        || !m_monitoringActive || m_visual.style==TopologyStyle::Classic || !isVisible()) return 0;
    return std::fmod(m_phase*0.035,6.283185307179586);
}

QPointF LiveTopologyView::visualPosition(const QPointF &base) const
{
    const qreal angle=orbitAngle();
    return {base.x()*qCos(angle)-base.y()*qSin(angle),base.x()*qSin(angle)+base.y()*qCos(angle)};
}

void LiveTopologyView::updateVisualGeometry()
{
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        const auto pos=visualPosition(m_positions.value(it.key()));
        it->group->setPos(pos);
        updateEdge(it.key(),pos,it->reachable);
    }
}

void LiveTopologyView::updateAnimationState()
{
    if (!m_monitoringActive || !m_animationEnabled || !isVisible()
        || m_visual.style==TopologyStyle::Classic) {
        stopMotion();
        return;
    }
    updateFrameBudget();
    m_sweep->setVisible(m_visual.style==TopologyStyle::RadarPulse && m_visual.intensity>0);
    m_radarRing->setVisible(m_visual.style==TopologyStyle::RadarPulse && m_visual.glow && m_visual.intensity>0);
    // Sweep covers the first device orbit instead of stopping inside it.
    const qreal scale=radarExtent()/SweepRadius;
    m_sweep->setScale(scale);
    m_radarRing->setScale(scale);
    if (!m_animationTimer.isActive()) {
        m_lastFrame=m_motionClock.elapsed();
        m_sampleStart=m_lastFrame;
        m_ticks=m_paints=0;m_tickCost=m_paintCost=0;
        m_pacer.reset();updateFrameBudget();
        m_animationTimer.start();
    }
}

void LiveTopologyView::stopMotion()
{
    m_animationTimer.stop();
    m_sweep->hide();
    m_radarRing->hide();
    m_dashOffset=0;
    m_phase=0;
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        if (it->halo) it->halo->hide();
        it->pulseStarted=-1;
        const auto pos=m_positions.value(it.key());
        it->group->setPos(pos);
        updateEdge(it.key(),pos,it->reachable);
    }
    viewport()->update();
}

void LiveTopologyView::advanceAnimation()
{
    if (!m_animationEnabled || !m_monitoringActive || !isVisible()
        || m_visual.style==TopologyStyle::Classic) { stopMotion(); return; }
    QElapsedTimer work;work.start();
    const qint64 now=m_motionClock.elapsed();
    const qreal dt=qBound(qreal(0),qreal(now-m_lastFrame)/1000,qreal(0.1));
    m_lastFrame=now;
    m_phase+=dt*m_visual.speed/100.0;
    m_sweep->setRotation(std::fmod(m_phase*90,360.0));
    m_radarRing->setOpacity(0.70+0.25*std::sin(m_phase*2.4));
    if (m_detailMotion) {
        m_dashOffset=std::fmod(m_phase*18,16.5);
        if (m_visual.orbit) {
            const qreal angle=orbitAngle();
            const qreal cosine=qCos(angle),sine=qSin(angle);
            const qreal degrees=angle*180.0/3.14159265358979323846;
            for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
                if (!it->group->isVisible()) continue;
                const auto base=m_positions.value(it.key());
                it->group->setPos(base.x()*cosine-base.y()*sine,base.x()*sine+base.y()*cosine);
                if (auto *edge=m_edges.value(it.key(),nullptr)) edge->setRotation(degrees);
            }
        }
        for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
            if (m_visual.style!=TopologyStyle::NeuralMesh && it->reachable && it->group->isVisible() && m_visual.animatedLinks) {
                if (auto *edge=m_edges.value(it.key(),nullptr)) {
                    auto pen=edge->pen();
                    if (pen.style()==Qt::CustomDashLine) {
                        pen.setDashOffset(m_dashOffset);
                        edge->setPen(pen);
                    }
                }
            }
            if (it->halo && it->pulseStarted>=0) {
                const qreal progress=qreal(now-it->pulseStarted)/PulseDurationMs;
                if (progress>=1.0 || !m_visual.glow) {it->halo->hide();it->pulseStarted=-1;}
                else {
                    it->halo->setScale(1+0.40*progress);
                    it->halo->setOpacity(0.85*(1-progress)*m_visual.intensity/100.0);
                }
            }
        }
    }
    viewport()->update();
    ++m_ticks;m_tickCost+=work.nsecsElapsed()/1000000.0;
    sampleFrameBudget(now);
}

void LiveTopologyView::drawBackground(QPainter *painter,const QRectF &rect)
{
    painter->fillRect(rect,topologyBase(palette()));
    if (m_visual.style==TopologyStyle::Classic) return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const auto p=palette();
    const auto gold=topologyGold(p);
    const qreal intensity=m_visual.intensity/100.0;
    const auto color=[&](int alpha) {auto value=gold;value.setAlpha(qBound(0,qRound(alpha*intensity),255));return value;};
    const auto phase=m_animationTimer.isActive()?m_phase:0;
    if (m_visual.glow) {
        QRadialGradient center(QPointF(0,0),qMax(qreal(320),qMin(qreal(1000),m_scene->sceneRect().width()/2)));
        center.setColorAt(0,color(m_visual.style==TopologyStyle::AuroraDepth?88:58));
        center.setColorAt(0.48,color(27));
        center.setColorAt(1,color(0));
        painter->fillRect(rect,center);
    }
    painter->setBrush(Qt::NoBrush);
    QPen grid(color(78),1.2);grid.setCosmetic(true);
    if (m_visual.style==TopologyStyle::RadarPulse) {
        const qreal extent=radarExtent();
        painter->setPen(grid);
        for (qreal radius:{extent*0.25,extent*0.50,extent*0.75,extent})
            painter->drawEllipse(QPointF(),radius,radius);
        // Track real layout radii, without treating radius as distance.
        QPen orbitPen(color(115),1.3,Qt::DotLine);orbitPen.setCosmetic(true);painter->setPen(orbitPen);
        for (const qreal radius:m_orbitRadii)
            if (radius<=extent) painter->drawEllipse(QPointF(),radius,radius);
        QPen tick(color(145),1.3);tick.setCosmetic(true);painter->setPen(tick);
        for (int i=0;i<72;++i) {
            const qreal angle=i*6.283185307179586/72;
            const QPointF unit(qCos(angle),qSin(angle));
            painter->drawLine(unit*(extent-(i%6==0?13:5)),unit*(extent+3));
        }
        if (m_animationTimer.isActive()) {
            const qreal angle=-phase*1.5707963267948966;
            const QPointF unit(qCos(angle),qSin(angle));
            QPen beam(color(230),2.2);beam.setCosmetic(true);painter->setPen(beam);
            painter->drawLine(unit*(HubRadius+4),unit*extent);
            if (m_visual.glow) {
                for (int i=0;i<2;++i) {
                    const qreal travel=std::fmod(phase*0.32+i*0.5,1.0);
                    const qreal radius=HubRadius+travel*(extent-HubRadius);
                    QPen wave(color(qRound(155*(1-travel))),2.3);wave.setCosmetic(true);
                    painter->setPen(wave);painter->drawEllipse(QPointF(),radius,radius);
                }
            }
        }
    } else if (m_visual.style==TopologyStyle::NeuralMesh) {
        // Keep the mesh a clearly decorative backdrop, not a network graph.
        const auto region=rect.intersected(QRectF(-650,-720,1300,1440));
        // Sub-pixel lattices cost work and create aliasing at large zoom-out.
        if (!region.isEmpty() && painter->worldTransform().m11()*32>=8) {
            painter->save();
            painter->setClipRect(region,Qt::IntersectClip);
            QPen mesh(color(43),1);mesh.setCosmetic(true);
            painter->setPen(mesh);
            painter->drawPath(neuralLattice());
            painter->restore();
        }
        QPen ring(color(130),1.8);ring.setCosmetic(true);
        painter->setPen(ring);
        const qreal radius=HubRadius+13;
        const QRectF hubRing(-radius,-radius,2*radius,2*radius);
        const int offset=qRound(std::fmod(phase*22,360.0)*16);
        for(int i=0;i<6;++i)
            painter->drawArc(hubRing,offset+i*60*16,36*16);
        QPen outer(color(65),1);outer.setCosmetic(true);
        painter->setPen(outer);
        painter->drawEllipse(QPointF(),radius+12,radius+12);
    } else {
        // Layered aurora bands rendered in scene coordinates; no raster textures or large frame buffers.
        for (int i=0;i<4;++i) {
            QPainterPath band;
            const qreal y=-330+i*150;
            const qreal offset=38*qSin(phase*0.35+i);
            band.moveTo(-760,y);
            band.cubicTo(-360,y-140+offset,300,y+150-offset,760,y-45);
            QPen glow(color(21),24);glow.setCapStyle(Qt::RoundCap);
            if (m_visual.glow) {painter->setPen(glow);painter->drawPath(band);}
            QPen line(color(67),1.7);line.setCosmetic(true);painter->setPen(line);painter->drawPath(band);
        }
        painter->setPen(grid);
        for (qreal radius:{190.0,340.0,490.0})
            painter->drawEllipse(QRectF(-radius,-radius*0.65,2*radius,1.3*radius));
    }
    // Persistent bright link core with a soft outer light. Never add links
    // between unrelated endpoints or interpret light as actual network traffic.
    if (m_detailMotion && m_visual.glow && intensity>0) {
        for (auto it=m_edges.cbegin();it!=m_edges.cend();++it) {
            const auto node=m_nodes.constFind(it.key());
            if (node==m_nodes.cend() || !node->reachable || !it.value()->isVisible()) continue;
            if (!it.value()->sceneBoundingRect().intersects(rect)) continue;
            painter->save();
            painter->setWorldTransform(it.value()->sceneTransform(),true);
            const auto path=it.value()->path();
            QPen glow(color(m_visual.style==TopologyStyle::NeuralMesh?64:38),m_visual.style==TopologyStyle::NeuralMesh?11:8);glow.setCosmetic(true);glow.setCapStyle(Qt::RoundCap);
            painter->setPen(glow);painter->drawPath(path);
            QPen core(color(110),1.4);core.setCosmetic(true);painter->setPen(core);painter->drawPath(path);
            painter->restore();
        }
    }
    const bool neural=m_visual.style==TopologyStyle::NeuralMesh;
    const bool trails=neural && m_visual.animatedLinks;
    if (m_detailMotion && m_animationTimer.isActive() && (m_visual.particles||trails) && intensity>0) {
        // Limit rich secondary trails on busy graphs; all real nodes remain visible.
        const bool rich=neural && m_nodes.size()<=RichNeuralLimit && m_pacer.target()>=45;
        int index=0;
        for (auto it=m_edges.cbegin();it!=m_edges.cend();++it) {
            const auto node=m_nodes.constFind(it.key());
            if (node==m_nodes.cend() || !node->reachable || !it.value()->isVisible()) continue;
            const qreal seed=std::fmod(index++*0.137,1.0);
            if (node->linkSamples.isEmpty() || !it.value()->sceneBoundingRect().intersects(rect)) continue;
            for (int pulse=0;pulse<(rich?2:1);++pulse) {
                const qreal travel=std::fmod(phase*(neural?0.34:0.26)+seed+pulse*0.5,1.0);
                const qreal progress=0.12+0.76*travel;
                const QPointF position=it.value()->mapToScene(sampledPoint(node->linkSamples,progress));
                if (trails) {
                    const qreal tail=qMax(qreal(0.12),progress-0.13);
                    QPainterPath trail(it.value()->mapToScene(sampledPoint(node->linkSamples,tail)));
                    for (int step=1;step<=5;++step)
                        trail.lineTo(it.value()->mapToScene(sampledPoint(node->linkSamples,tail+(progress-tail)*step/5)));
                    if (m_visual.glow && rich) {
                        QPen haze(color(68),9);haze.setCosmetic(true);haze.setCapStyle(Qt::RoundCap);
                        painter->setPen(haze);painter->setBrush(Qt::NoBrush);painter->drawPath(trail);
                    }
                    QPen light(color(245),3);light.setCosmetic(true);light.setCapStyle(Qt::RoundCap);
                    painter->setPen(light);painter->setBrush(Qt::NoBrush);painter->drawPath(trail);
                }
                if (!m_visual.particles || !rect.adjusted(-10,-10,10,10).contains(position)) continue;
                painter->setPen(Qt::NoPen);
                if (m_visual.glow && (!neural||rich)) {
                    painter->setBrush(color(95));painter->drawEllipse(position,9,9);
                }
                painter->setBrush(color(255));painter->drawEllipse(position,4,4);
            }
        }
    }
    painter->restore();
}

QString LiveTopologyView::rendererStatus() const
{
    if (m_gpuActive) return trTopology("OpenGL etkin");
    if (m_gpuPending) return trTopology("OpenGL hazırlanıyor");
    if (m_visual.renderer==TopologyRenderer::OpenGL && m_gpuFailed)
        return trTopology("OpenGL kullanılamıyor · CPU");
    return trTopology("CPU çizimi");
}

void LiveTopologyView::useCpuViewport()
{
    ++m_rendererGeneration;
    if (m_gpuPending || m_gpuActive) {
        m_gpuPending=false;
        m_gpuActive=false;
        setViewport(new QWidget);
        setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    }
}

void LiveTopologyView::updateRenderer()
{
    // Automatic is intentionally conservative until real desktop GPU
    // compatibility is measured. Only explicit OpenGL selection probes it.
    if (m_visual.renderer!=TopologyRenderer::OpenGL) {
        useCpuViewport();
        return;
    }
    if (!isVisible() || m_gpuActive || m_gpuPending || m_gpuFailed) return;
#ifdef LEORADAR_HAS_OPENGL_VIEWPORT
    const QString platform=QGuiApplication::platformName();
    if (platform.startsWith("offscreen") || platform.startsWith("minimal") || platform=="vnc") {
        m_gpuFailed=true;return;
    }
    QOpenGLContext probe;
    if (!probe.create()) {m_gpuFailed=true;return;}
    QOffscreenSurface surface;
    surface.setFormat(probe.format());
    surface.create();
    if (!surface.isValid() || !probe.makeCurrent(&surface)) {m_gpuFailed=true;return;}
    probe.doneCurrent();
    const auto format=probe.format();
    auto *gl=new QOpenGLWidget;
    gl->setFormat(format);
    m_gpuPending=true;
    const quint64 generation=++m_rendererGeneration;
    setViewport(gl);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    const QPointer<QOpenGLWidget> guard(gl);
    QTimer::singleShot(500,this,[this,guard,generation] {
        if (generation!=m_rendererGeneration || !guard || viewport()!=guard.data()) return;
        if (!isVisible()) {useCpuViewport();return;}
        if (!guard->isValid()) {m_gpuFailed=true;useCpuViewport();return;}
        m_gpuPending=false;m_gpuActive=true;
    });
#else
    m_gpuFailed=true;
#endif
}

double LiveTopologyView::displayRefreshRate() const
{
    const auto *display=window() && window()->windowHandle()?window()->windowHandle()->screen():screen();
    const double rate=display?display->refreshRate():60.0;
    return std::isfinite(rate)&&rate>=20&&rate<=1000?rate:60.0;
}

void LiveTopologyView::updateFrameBudget()
{
    m_pacer.configure(TopologyFramePacer::ceiling(displayRefreshRate(),m_visual.fps,m_detailMotion),
                      m_visual.fps==0||m_visual.adaptive);
    const int interval=TopologyFramePacer::interval(m_pacer.target());
    if (m_animationTimer.interval()!=interval) m_animationTimer.setInterval(interval);
}

void LiveTopologyView::sampleFrameBudget(qint64 now)
{
    const auto elapsed=now-m_sampleStart;
    if (elapsed<1000) return;
    // Also detects dragging between monitors / refresh-rate changes without
    // trusting a stale screen pointer. Work time includes scene updates and
    // paint submission, not GPU execution or measured presentation FPS.
    updateFrameBudget();
    if(m_ticks>0 && m_paints>0) {
        // Qt may coalesce viewport updates; count the slower of timer and
        // actual paint cadence so an overloaded view cannot ramp up blindly.
        const int completed=qMin(m_ticks,m_paints);
        m_pacer.sample(m_tickCost/m_ticks+m_paintCost/m_paints,
                      double(elapsed)/completed,true);
    }
    updateFrameBudget();
    m_ticks=m_paints=0;m_tickCost=m_paintCost=0;m_sampleStart=now;
}

void LiveTopologyView::paintEvent(QPaintEvent *event)
{
    QElapsedTimer timer;timer.start();
    QGraphicsView::paintEvent(event);
    if(m_animationTimer.isActive()) {++m_paints;m_paintCost+=timer.nsecsElapsed()/1000000.0;}
}

void LiveTopologyView::updateRadarGeometry()
{
    qreal extent=BaseOrbit+NodeRadius+14;
    QSet<int> radii;
    for (const auto &pos:m_positions) {
        const qreal radius=QLineF(QPointF(),pos).length();
        extent=qMax(extent,radius+NodeRadius+14);
        if (radius<=660) radii.insert(qRound(radius));
    }
    m_radarExtent=qMin(qreal(660),extent);
    m_orbitRadii.clear();
    for (int radius:radii) m_orbitRadii.append(radius);
    std::sort(m_orbitRadii.begin(),m_orbitRadii.end());
}
