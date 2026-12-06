#include "live_topology_view.h"
#include "younglion_icons.h"
#include "network_map.h"
#include <QGraphicsPixmapItem>
#include <QFontMetricsF>
#include <QRadialGradient>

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

QColor mixed(const QColor &a,const QColor &b,qreal amount)
{
    return QColor::fromRgbF(a.redF()*(1-amount)+b.redF()*amount,
        a.greenF()*(1-amount)+b.greenF()*amount,a.blueF()*(1-amount)+b.blueF()*amount);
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
        m_selected = selected;
        refreshPalette();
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
    if (scope.protocol() == QAbstractSocket::IPv4Protocol && prefix >= 0 && prefix <= 32) {
        for (const auto &route : routes) {
            if (interfaceIndex <= 0) continue;
            if (route.interfaceName.isEmpty() || !route.gateway.isInSubnet(scope, prefix))
                continue;
            if (interfaceIndex > 0) {
                const auto iface = QNetworkInterface::interfaceFromIndex(interfaceIndex);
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
    m_detailMotion = current.size() <= DetailedMotionLimit;
    int reachable = 0;
    int unverified = 0;
    for (auto it = current.cbegin(); it != current.cend(); ++it) {
        const auto ip = it.key();
        const bool online = it->reachability == DeviceReachability::Reachable;
        online ? ++reachable : ++unverified;
        if (!m_positions.contains(ip)) { m_positions.insert(ip, allocatePosition(ip)); addedNode = true; }
        const QRectF previousNodeBounds = m_nodes.contains(ip)
            ? m_nodes.value(ip).group->boundingRect() : QRectF();
        updateNode(it.value(), m_positions.value(ip));
        geometryChanged = geometryChanged
            || previousNodeBounds != m_nodes.value(ip).group->boundingRect();
    }
    m_summary = current.isEmpty()
        ? trTopology("Bu kapsamda cihaz bulunamadı")
        : trTopology("%1 cihaz · %2 erişilebilir · %3 doğrulanmadı")
              .arg(current.size()).arg(reachable).arg(unverified);
    if (geometryChanged)
        m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-120, -120, 120, 120));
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

void LiveTopologyView::setShowUnverified(bool enabled)
{
    if (m_showUnverified == enabled) return;
    m_showUnverified = enabled;
    refreshVisibility();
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
    if (m_scene->items().isEmpty()) return;
    m_fitting = true;
    fitInView(m_scene->itemsBoundingRect().adjusted(-90, -90, 90, 90),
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
    m_hubText=label;
    QFont hubFont=font();hubFont.setPointSizeF(9);
    m_hubLabel->setFont(hubFont);
    QStringList lines=label.split(QLatin1Char('\n'));
    for (auto &line:lines) line=QFontMetricsF(hubFont).elidedText(line,Qt::ElideRight,126);
    m_hubLabel->setText(lines.join(QLatin1Char('\n')));
    const auto bounds=m_hubLabel->boundingRect();
    m_hubLabel->setPos(-bounds.width()/2,1);
    m_hub->setToolTip(tooltip);
    const auto p=palette();
    const auto accent=p.color(QPalette::Highlight);
    QRadialGradient fill(QPointF(-20,-24),HubRadius*1.6);
    fill.setColorAt(0,mixed(p.color(QPalette::Base),accent,0.27));
    fill.setColorAt(1,mixed(p.color(QPalette::Base),accent,0.08));
    m_hubCircle->setBrush(fill);
    m_hubCircle->setPen(QPen(accent,2.4));
    m_hubLabel->setBrush(p.color(QPalette::Text));
    const auto icon=youngLionIcon("network/router",accent).pixmap(24,24);
    m_hubIcon->setPixmap(icon);
    m_hubIcon->setPos(-12,-34);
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
    if (m_detailMotion && m_monitoringActive && m_animationEnabled && isVisible() && changed) {
        if (!it->halo) {
            it->halo = new QGraphicsEllipseItem(-NodeRadius-5,-NodeRadius-5,(NodeRadius+5)*2,(NodeRadius+5)*2,it->group);
            it->halo->setZValue(-1);
            it->halo->setAcceptedMouseButtons(Qt::NoButton);
            it->halo->setBrush(Qt::NoBrush);
            it->halo->setData(10, QStringLiteral("device-pulse"));
        }
        QPen haloPen(online ? palette().color(QPalette::Highlight) : palette().color(QPalette::Mid), 2);
        haloPen.setCosmetic(true);
        it->halo->setPen(haloPen);
        it->halo->setScale(1.0);
        it->halo->setOpacity(0.85);
        it->halo->show();
        it->pulseStarted = m_motionClock.elapsed();
    } else if (!m_detailMotion && it->halo) {
        it->halo->hide();
        it->pulseStarted = -1;
    }
    it->group->setPos(position);
    it->group->setToolTip(deviceDescription(device));
    it->iconId=deviceIcon(device);
    it->label->setText(ip);
    // Preserve the entire IPv4 address inside the shared circle, even at large font scales.
    it->label->setScale(1);
    const auto bounds=it->label->boundingRect();
    const qreal scale=qMin(qreal(1),qreal(98)/qMax(qreal(1),bounds.width()));
    it->label->setScale(scale);
    it->label->setPos(-bounds.width()*scale/2,3);
    const auto displayName=device.hostname.section(QLatin1Char('.'),0,0);
    it->name->setText(QFontMetricsF(it->name->font()).elidedText(displayName,Qt::ElideRight,82));
    it->name->setPos(-it->name->boundingRect().width()/2,20);
    it->name->setVisible(!displayName.isEmpty());
    styleNode(it.value());
    updateEdge(ip, position, online);
}

void LiveTopologyView::styleNode(NodeItems &node)
{
    const auto p=palette();
    const auto accent=node.reachable?p.color(QPalette::Highlight):p.color(QPalette::Mid);
    const auto base=p.color(QPalette::Base);
    QRadialGradient fill(QPointF(-18,-20),NodeRadius*1.5);
    fill.setColorAt(0,mixed(base,accent,node.reachable?0.23:0.12));
    fill.setColorAt(1,mixed(base,accent,0.04));
    node.circle->setBrush(fill);
    QPen border(node.group->isSelected()?p.color(QPalette::Text):accent,node.group->isSelected()?3:1.7,
        node.reachable?Qt::SolidLine:Qt::DashLine);
    border.setCosmetic(true);
    node.circle->setPen(border);
    node.label->setBrush(p.color(QPalette::Text));
    node.name->setBrush(mixed(p.color(QPalette::Text),base,0.25));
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
        edge = m_scene->addLine(QLineF(QPointF(0, 0), position));
        edge->setZValue(-1);
        edge->setToolTip(trTopology("Mantıksal izleme ilişkisi · Fiziksel bağlantı değil"));
        m_edges.insert(ip, edge);
    }
    edge->setLine(QLineF(0, 0, position.x(), position.y()));
    QPen pen(reachable ? palette().color(QPalette::Highlight)
                       : palette().color(QPalette::Mid),
             reachable ? 2.0 : 1.3,
             reachable ? Qt::SolidLine : Qt::DashLine);
    pen.setCosmetic(true);
    if (reachable && m_monitoringActive && m_animationEnabled && m_detailMotion)
        pen.setDashPattern({5.0, 4.0});
    pen.setDashOffset(m_dashOffset);
    edge->setPen(pen);
}

void LiveTopologyView::refreshPalette()
{
    updateHub(m_hubText, m_hub->toolTip());
    auto color = palette().color(QPalette::Highlight);
    QConicalGradient gradient(QPointF(0,0),0);
    auto strong=color; strong.setAlpha(64);
    auto clear=color; clear.setAlpha(0);
    gradient.setColorAt(0,strong); gradient.setColorAt(52.0/360.0,clear); gradient.setColorAt(1,clear);
    m_sweep->setBrush(gradient);
    color.setAlpha(100);
    QPen ringPen(color,1); ringPen.setCosmetic(true);
    m_radarRing->setPen(ringPen);
    m_radarRing->setBrush(Qt::NoBrush);
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        styleNode(it.value());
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

void LiveTopologyView::updateAnimationState()
{
    if (!m_monitoringActive || !m_animationEnabled || !isVisible()) {
        stopMotion();
        return;
    }
    const int interval = m_detailMotion ? 33 : 100;
    if (m_animationTimer.interval() != interval) m_animationTimer.setInterval(interval);
    m_sweep->show();
    m_radarRing->show();
    if (!m_animationTimer.isActive()) m_animationTimer.start();
}

void LiveTopologyView::stopMotion()
{
    m_animationTimer.stop();
    m_sweep->hide();
    m_radarRing->hide();
    m_dashOffset = 0;
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        if (it->halo) it->halo->hide();
        it->pulseStarted=-1;
    }
}

void LiveTopologyView::advanceAnimation()
{
    if (!m_animationEnabled || !m_monitoringActive || !isVisible()) { stopMotion(); return; }
    const qint64 now = m_motionClock.elapsed();
    m_sweep->setRotation(std::fmod(now*0.09,360.0));
    m_radarRing->setOpacity(0.55+0.35*std::sin(now*0.003));
    if (!m_detailMotion) return;
    m_dashOffset = std::fmod(now*0.018,9.0);
    for (auto it=m_nodes.begin();it!=m_nodes.end();++it) {
        if (it->reachable && it->group->isVisible()) {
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
            if (progress>=1.0) {it->halo->hide();it->pulseStarted=-1;}
            else {
                it->halo->setScale(1+0.40*progress);
                it->halo->setOpacity(0.85*(1-progress));
            }
        }
    }
}
