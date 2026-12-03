#include "network_map_page.h"

#include "design_tokens.h"
#include "theme_manager.h"

#include <QApplication>
#include <QAction>
#include <QResizeEvent>
#include <QPixmap>
#include <QStyle>
#include <QShowEvent>
#include <QShortcut>
#include <QKeySequence>
#include <QAbstractSocket>
#include <QClipboard>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMenu>
#include <QToolButton>
#include <QSizePolicy>
#include <QScrollArea>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QSettings>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSlider>
#include <QLocale>
#include <QStyleOptionGraphicsItem>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <functional>

namespace {
QString trMap(const char *key) { return QCoreApplication::translate("LeoRadar", key); }

struct MapColors {
    QColor canvas, surface, raised, border, text, muted, gold, selected, online, warning, critical;
};

MapColors colors()
{
    const auto p = ThemeManager::currentPalette();
    using DesignTokens::color;
    return {color(p,"CANVAS"), color(p,"SURFACE"), color(p,"RAISED"),
            color(p,"BORDER"), color(p,"TEXT"), color(p,"SECONDARY_TEXT"),
            color(p,"PRIMARY"), color(p,"SELECTED"), DesignTokens::successColor(p),
            QColor(p == DesignTokens::Palette::Light ? "#8A5600" : "#E8B454"),
            QColor(p == DesignTokens::Palette::Light ? "#A12C32" : "#F18B90")};
}


struct ReplayOption { MapReplayFilter filter; const char *label; };
constexpr ReplayOption ReplayFilters[] = {
    {MapReplayFilter::Seen, "Görülen cihazlar"},
    {MapReplayFilter::Added, "Yeni görülen cihazlar"},
    {MapReplayFilter::Missing, "Artık görülmeyen cihazlar"},
    {MapReplayFilter::Changed, "Değişen cihazlar"}
};

constexpr int SecurityMode = 100;
struct LayerOption { int mode; const char *label; };
constexpr LayerOption Layers[] = {
    {int(MapPerformanceLayer::Off), "Standart harita"},
    {SecurityMode, "Cihaz ve güvenlik"},
    {int(MapPerformanceLayer::Latency), "Gecikme (ICMP)"},
    {int(MapPerformanceLayer::Reachability), "Erişilebilirlik"},
    {int(MapPerformanceLayer::DetectionRate), "Geçmiş IP tespit oranı"}
};

QString kindText(MapDeviceKind kind)
{
    using K = MapDeviceKind;
    switch (kind) {
    case K::Router: return trMap("Yönlendirici");
    case K::Switch: return trMap("Ağ anahtarı");
    case K::AccessPoint: return trMap("Erişim noktası");
    case K::Computer: return trMap("Bilgisayar");
    case K::Phone: return trMap("Telefon");
    case K::Server: return trMap("Sunucu");
    case K::Printer: return trMap("Yazıcı");
    case K::Camera: return trMap("Kamera");
    case K::IoT: return trMap("IoT cihazı");
    case K::Television: return trMap("Televizyon");
    case K::VirtualMachine: return trMap("Sanal makine");
    case K::Nas: return QStringLiteral("NAS");
    case K::Tablet: return trMap("Tablet");
    case K::Unknown: return trMap("Tür bilinmiyor");
    }
    return {};
}

QString confidenceText(MapDeviceConfidence confidence)
{
    switch (confidence) {
    case MapDeviceConfidence::Low: return trMap("Düşük güven");
    case MapDeviceConfidence::Medium: return trMap("Orta güven");
    default: return trMap("Yetersiz kanıt");
    }
}

QStringList securitySignals(const MapDeviceAssessment &a)
{
    QStringList result;
    if (a.addressReassigned) result << trMap("IP yeniden atanmış");
    if (a.multipleAddresses) result << trMap("MAC birden fazla IP'de");
    if (a.newlyObserved) result << trMap("Yeni gözlem");
    if (a.trusted) result << trMap("Güvenilir işaretli");
    if (result.isEmpty()) result << trMap("Risk değerlendirilmedi");
    return result;
}

void drawThumbnail(QPainter *p, MapDeviceKind kind, const MapColors &palette)
{
    using K = MapDeviceKind;
    p->save();
    p->translate(10, 9);
    p->setPen(Qt::NoPen);
    p->setBrush(palette.surface);
    p->drawRoundedRect(QRectF(0, 0, 34, 34), 6, 6);
    p->translate(5, 5);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(kind == K::Unknown ? palette.muted : palette.gold, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (kind) {
    case K::Router:
    case K::AccessPoint:
        p->drawRoundedRect(QRectF(2, 12, 20, 8), 2, 2);
        p->drawLine(QPointF(5,12), QPointF(5,5)); p->drawLine(QPointF(19,12), QPointF(19,5));
        p->drawArc(QRectF(8,2,8,8), 30*16,120*16); p->drawPoint(QPointF(12,8));
        p->drawPoint(QPointF(6,16)); p->drawPoint(QPointF(10,16)); break;
    case K::Switch:
        p->drawRoundedRect(QRectF(1,7,22,11),2,2);
        for (int i = 0; i < 4; ++i) {
            p->drawRect(QRectF(4 + i * 5, 10, 3, 4));
        }
        break;
    case K::Phone:
    case K::Tablet:
        p->drawRoundedRect(QRectF(kind == K::Phone ? 6 : 3,1,kind == K::Phone ? 12 : 18,22),2,2);
        p->drawLine(QPointF(10,19),QPointF(14,19)); break;
    case K::Computer:
    case K::Television:
    case K::VirtualMachine:
        p->drawRoundedRect(QRectF(1,3,22,15),2,2);
        p->drawLine(QPointF(12,18),QPointF(12,22)); p->drawLine(QPointF(7,22),QPointF(17,22));
        if (kind == K::VirtualMachine) p->drawRect(QRectF(7,7,10,7));
        if (kind == K::Television) {
            p->drawLine(QPointF(9, 6), QPointF(15, 6));
        }
        break;
    case K::Server:
    case K::Nas:
        for (int i=0;i<3;++i) { p->drawRoundedRect(QRectF(3,2+i*7,18,6),1,1); p->drawPoint(QPointF(6,5+i*7)); }
        break;
    case K::Printer:
        p->drawRect(QRectF(6,2,12,6)); p->drawRoundedRect(QRectF(2,8,20,10),2,2);
        p->drawRect(QRectF(6,14,12,8)); p->drawPoint(QPointF(18,11)); break;
    case K::Camera:
        p->drawRoundedRect(QRectF(2,6,14,12),2,2);
        p->drawPolygon(QPolygonF(QList<QPointF>{QPointF(16,10),QPointF(22,7),QPointF(22,17),QPointF(16,14)}));
        p->drawEllipse(QRectF(6,10,5,5)); break;
    case K::IoT:
        p->drawRoundedRect(QRectF(6,6,12,12),2,2);
        for (int i=0;i<3;++i) { const int v=8+i*4; p->drawLine(v,2,v,6); p->drawLine(v,18,v,22); p->drawLine(2,v,6,v); p->drawLine(18,v,22,v); }
        p->drawEllipse(QRectF(10,10,4,4)); break;
    case K::Unknown:
        p->drawRoundedRect(QRectF(3,3,18,18),3,3);
        p->drawText(QRectF(3,3,18,18),Qt::AlignCenter,QStringLiteral("?")); break;
    }
    p->restore();
}

QColor heatColor(MapHeatLevel level, const MapColors &p)
{
    switch (level) {
    case MapHeatLevel::Good: return p.online;
    case MapHeatLevel::Fair: return p.warning;
    case MapHeatLevel::Poor: return p.critical;
    case MapHeatLevel::Unknown: return p.muted;
    }
    return p.muted;
}

QString readingText(MapPerformanceLayer layer, const MapPerformanceReading &reading)
{
    if (!reading.value) return trMap("Ölçüm yok");
    if (layer == MapPerformanceLayer::Latency)
        return QStringLiteral("%1 ms").arg(*reading.value, 0, 'f', 1);
    if (layer == MapPerformanceLayer::DetectionRate)
        return QStringLiteral("%1%").arg(*reading.value, 0, 'f', 1);
    return trMap("Çevrimiçi");
}

class MapView final : public QGraphicsView
{
public:
    using QGraphicsView::QGraphicsView;
    std::function<void()> zoomChanged;
    std::function<void()> widthChanged;
    void zoomBy(qreal factor)
    {
        const qreal current = transform().m11();
        const qreal desired = qBound<qreal>(0.0001, current * factor, 3.0);
        scale(desired / current, desired / current);
        if (zoomChanged) zoomChanged();
    }
protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QGraphicsView::resizeEvent(event);
        if (widthChanged && event->oldSize().width() != event->size().width())
            widthChanged();
    }
    void wheelEvent(QWheelEvent *event) override
    {
        if (event->angleDelta().y() == 0) {
            QGraphicsView::wheelEvent(event);
            return;
        }
        const auto previous = transformationAnchor();
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        zoomBy(event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15);
        setTransformationAnchor(previous);
        event->accept();
    }
};

constexpr qreal NodeWidth = 218;
constexpr qreal NodeHeight = 80;
constexpr qreal Gap = 10;
int columnsForWidth(int width)
{
    return qBound(2, int((width - 72) / (NodeWidth + Gap)), 4);
}

class DeviceNode final : public QGraphicsItem
{
public:
    DeviceNode(const Device &device, bool local, const MapColors &palette,
               MapPerformanceLayer layer, const MapPerformanceReading &reading,
               const QString &replayStatus, const QColor &replayColor,
               const MapDeviceAssessment &assessment, bool security)
        : m_device(device), m_local(local), m_colors(palette), m_layer(layer), m_reading(reading),
          m_replayStatus(replayStatus), m_replayColor(replayColor), m_assessment(assessment), m_security(security)
    {
        setFlag(ItemIsSelectable);
        setFlag(ItemIsFocusable);
        setAcceptHoverEvents(true);
        setCursor(Qt::PointingHandCursor);
        setData(0, device.address.toString());
        setToolTip(QStringLiteral("<qt>%1<br>%2<br>%3</qt>")
            .arg(device.address.toString().toHtmlEscaped(), device.hostname.toHtmlEscaped(),
                 device.macAddress.toHtmlEscaped()));
        if (!m_replayStatus.isEmpty()) setData(3, m_replayStatus);
        setData(4, int(m_assessment.kind));
        setData(5, m_assessment.trusted);
        setToolTip(toolTip() + QStringLiteral(" · ") + kindText(m_assessment.kind).toHtmlEscaped());
        if (m_layer != MapPerformanceLayer::Off) {
            setData(1, readingText(m_layer, m_reading));
            setData(2, int(m_reading.level));
            setToolTip(toolTip() + QStringLiteral(" · ") + readingText(m_layer, m_reading).toHtmlEscaped());
        }
    }

    QRectF boundingRect() const override { return QRectF(-2, -2, NodeWidth + 4, NodeHeight + 4); }

    void paint(QPainter *p, const QStyleOptionGraphicsItem *option, QWidget *) override
    {
        const bool online = m_device.reachability == DeviceReachability::Reachable;
        const bool selected = option->state.testFlag(QStyle::State_Selected);
        const bool hovered = option->state.testFlag(QStyle::State_MouseOver);
        p->setRenderHint(QPainter::Antialiasing);
        const bool heat = m_layer != MapPerformanceLayer::Off;
        const QColor metricColor = heatColor(m_reading.level, m_colors);
        QColor background = selected ? m_colors.selected : m_colors.raised;
        if (heat && m_reading.level != MapHeatLevel::Unknown && !selected) {
            constexpr qreal mix = 0.14;
            background.setRedF(background.redF() * (1 - mix) + metricColor.redF() * mix);
            background.setGreenF(background.greenF() * (1 - mix) + metricColor.greenF() * mix);
            background.setBlueF(background.blueF() * (1 - mix) + metricColor.blueF() * mix);
        }
        p->setPen(QPen(selected || hovered ? m_colors.gold : heat ? metricColor : m_colors.border,
                      selected ? 2 : heat ? 2 : 1));
        p->setBrush(background);
        p->drawRoundedRect(QRectF(0, 0, NodeWidth, NodeHeight), 10, 10);
        p->setPen(Qt::NoPen);
        p->setBrush(m_replayColor.isValid() ? m_replayColor : online ? m_colors.online : m_colors.muted);
        drawThumbnail(p, m_assessment.kind, m_colors);
        p->setPen(Qt::NoPen);
        p->setBrush(m_replayColor.isValid() ? m_replayColor : online ? m_colors.online : m_colors.muted);
        p->drawEllipse(QRectF(36, 35, 8, 8));
        QFont font = QApplication::font();
        font.setPixelSize(15);
        font.setBold(true);
        p->setFont(font);
        p->setPen(m_colors.text);
        p->drawText(QRectF(50, 6, NodeWidth - 61, 24), Qt::AlignVCenter,
                    m_device.address.toString());
        font.setPixelSize(12);
        font.setBold(false);
        p->setFont(font);
        p->setPen(m_colors.muted);
        const QString host = m_security ? kindText(m_assessment.kind) : m_device.hostname.isEmpty()
            ? kindText(m_assessment.kind) : m_device.hostname;
        p->drawText(QRectF(50, 30, NodeWidth - 62, 18), Qt::AlignVCenter,
                    p->fontMetrics().elidedText(host, Qt::ElideRight, int(NodeWidth - 62)));
        const QString state = m_security ? securitySignals(m_assessment).first() : !m_replayStatus.isEmpty() ? m_replayStatus : online ? trMap("Çevrimiçi") : trMap("Bilinmiyor");
        const QString meta = m_security ? QString() : heat ? readingText(m_layer, m_reading) : m_local ? trMap("Bu cihaz") : m_device.latencyMs
            ? QStringLiteral("%1 ms").arg(*m_device.latencyMs, 0, 'f', 1) : QString();
        const int available = int(NodeWidth - 24);
        const int metaWidth = meta.isEmpty() ? 0 : qMin(available / 2, p->fontMetrics().horizontalAdvance(meta) + 4);
        const int stateWidth = available - metaWidth - (metaWidth ? 6 : 0);
        const QColor securityColor = (m_assessment.addressReassigned || m_assessment.multipleAddresses || m_assessment.newlyObserved)
            ? m_colors.warning : m_assessment.trusted ? m_colors.online : m_colors.muted;
        p->setPen(m_security ? securityColor : m_replayColor.isValid() ? m_replayColor : online ? m_colors.online : m_colors.muted);
        p->drawText(QRectF(12, 53, stateWidth, 18), Qt::AlignVCenter,
                    p->fontMetrics().elidedText(state, Qt::ElideRight, stateWidth));
        p->setPen(heat ? metricColor : m_local ? m_colors.gold : m_colors.muted);
        p->drawText(QRectF(NodeWidth - 12 - metaWidth, 53, metaWidth, 18), Qt::AlignVCenter | Qt::AlignRight,
                    p->fontMetrics().elidedText(meta, Qt::ElideRight, metaWidth));
    }
private:
    Device m_device;
    bool m_local;
    MapColors m_colors;
    MapPerformanceLayer m_layer;
    MapPerformanceReading m_reading;
    QString m_replayStatus;
    QColor m_replayColor;
    MapDeviceAssessment m_assessment;
    bool m_security;
};

QGraphicsSimpleTextItem *sceneText(QGraphicsScene *scene, const QString &text, const QColor &color,
                                  QPointF position, int pixels, bool bold = false)
{
    QFont font = QApplication::font();
    font.setPixelSize(pixels);
    font.setBold(bold);
    auto *item = scene->addSimpleText(text, font);
    item->setBrush(color);
    item->setPos(position);
    return item;
}

QLabel *plainLabel(QWidget *parent, const char *name)
{
    auto *label = new QLabel(parent);
    label->setObjectName(QString::fromLatin1(name));
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}
}

NetworkMapPage::NetworkMapPage(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    setObjectName("NetworkMapPage");
    const auto savedTrust = QSettings().value(QStringLiteral("networkMap/trustedMacs")).toStringList();
    for (const auto &mac : savedTrust) m_trusted.insert(mac);
    layout->setContentsMargins(4, 6, 4, 6);
    layout->setSpacing(6);
    auto *heading = new QHBoxLayout;
    auto *title = new QLabel(trMap("Ağ Haritası"), this);
    title->setObjectName("PageTitle");
    heading->addWidget(title);
    heading->addStretch();
    m_count = plainLabel(this, "Subtitle");
    heading->addWidget(m_count);
    m_scan = new QPushButton(trMap("Taramayı başlat"), this);
    m_scan->setObjectName("Primary");
    heading->addWidget(m_scan);
    layout->addLayout(heading);

    auto *controls = new QHBoxLayout;
    controls->setSpacing(6);
    m_search = new QLineEdit(this);
    m_search->setObjectName("MapSearch");
    m_search->setPlaceholderText(trMap("Cihaz ara…"));
    m_search->setToolTip(trMap("IP, ana makine adı, MAC veya üretici ara…"));
    m_search->setMinimumWidth(80);
    m_search->setAccessibleName(trMap("Cihazlarda ara"));
    m_search->setClearButtonEnabled(true);
    controls->addWidget(m_search, 1);
    m_performance = new QComboBox(this);
    m_performance->setObjectName("MapPerformanceLayer");
    m_performance->setAccessibleName(trMap("Network Performance Heatmap"));
    m_performance->setToolTip(trMap("Network Performance Heatmap"));
    m_performance->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_performance->setMinimumContentsLength(12);
    for (const auto &option : Layers)
        m_performance->addItem(trMap(option.label), option.mode);
    controls->addWidget(m_performance);
    m_filtersToggle = new QPushButton(trMap("Filtreler"), this);
    m_filtersToggle->setObjectName("MapFiltersToggle");
    m_filtersToggle->setCheckable(true);
    controls->addWidget(m_filtersToggle);
    m_historyToggle = new QPushButton(trMap("Geçmiş"), this);
    m_historyToggle->setObjectName("MapHistoryToggle");
    m_historyToggle->setCheckable(true);
    m_historyToggle->setToolTip(trMap("Network Time Machine"));
    controls->addWidget(m_historyToggle);
    auto *more = new QToolButton(this);
    more->setObjectName("MapMore");
    more->setText(QStringLiteral("⋯"));
    more->setAccessibleName(trMap("Diğer harita seçenekleri"));
    more->setToolTip(trMap("Diğer harita seçenekleri"));
    more->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(more);
    auto *reset = menu->addAction(trMap("Görünümü sıfırla"));
    auto *save = menu->addAction(trMap("PNG kaydet"));
    menu->addSeparator();
    auto *info = menu->addAction(trMap("Harita hakkında"));
    more->setMenu(menu);
    controls->addWidget(more);
    layout->addLayout(controls);

    m_filterPanel = new QWidget(this);
    m_filterPanel->setObjectName("MapFilterPanel");
    auto *filters = new QHBoxLayout(m_filterPanel);
    filters->setContentsMargins(0, 0, 0, 0);
    m_status = new QComboBox(m_filterPanel);
    m_status->setObjectName("MapStatus");
    m_status->setAccessibleName(trMap("Cihaz durumuna göre filtrele"));
    m_status->addItem(trMap("Tüm durumlar"), int(MapStatusFilter::All));
    m_status->addItem(trMap("Çevrimiçi"), int(MapStatusFilter::Reachable));
    m_status->addItem(trMap("Bilinmiyor"), int(MapStatusFilter::Unknown));
    filters->addWidget(m_status);
    m_group = new QComboBox(m_filterPanel);
    m_group->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_group->setMinimumContentsLength(12);
    m_group->setObjectName("MapGroup");
    m_group->setAccessibleName(trMap("Adres grubu"));
    m_group->addItem(trMap("Tüm adres grupları"), QString());
    filters->addWidget(m_group, 1);
    auto *clearFilters = new QPushButton(trMap("Filtreleri temizle"), m_filterPanel);
    filters->addWidget(clearFilters);
    layout->addWidget(m_filterPanel);
    m_filterPanel->hide();

    m_performanceLegend = plainLabel(this, "MapPerformanceLegend");
    m_performanceLegend->setMinimumWidth(0);
    layout->addWidget(m_performanceLegend);
    m_performanceLegend->hide();

    auto *toolbar = new QHBoxLayout;
    m_scopeLabel = plainLabel(this, "MetricHint");
    toolbar->addWidget(m_scopeLabel, 1);
    auto *minus = new QPushButton(QStringLiteral("−"), this);
    minus->setAccessibleName(trMap("Uzaklaştır"));
    minus->setToolTip(trMap("Uzaklaştır"));
    auto *plus = new QPushButton(QStringLiteral("+"), this);
    plus->setAccessibleName(trMap("Yakınlaştır"));
    plus->setToolTip(trMap("Yakınlaştır"));
    m_zoom = plainLabel(this, "ContextValue");
    m_zoom->setMinimumWidth(52);
    m_zoom->setAlignment(Qt::AlignCenter);
    auto *fit = new QPushButton(QStringLiteral("⊡"), this);
    fit->setAccessibleName(trMap("Haritaya sığdır"));
    fit->setToolTip(trMap("Haritaya sığdır"));
    toolbar->addWidget(minus);
    toolbar->addWidget(m_zoom);
    toolbar->addWidget(plus);
    toolbar->addWidget(fit);
    m_scopeLabel->setToolTip(trMap("Mantıksal keşif haritası · Fiziksel bağlantılar ve ağ geçidi doğrulanmamıştır."));

    m_scene = new QGraphicsScene(this);
    auto *view = new MapView(m_scene, this);
    m_view = view;
    m_view->setObjectName("NetworkMapView");
    m_view->setAccessibleName(trMap("Ağ Haritası"));
    m_view->setAccessibleDescription(trMap("N/P: sonraki/önceki cihaz · Enter: ayrıntılar · +/-: yakınlaştırma · 0: sığdır"));
    m_view->setDragMode(QGraphicsView::ScrollHandDrag);
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    m_view->setTransformationAnchor(QGraphicsView::AnchorViewCenter);
    m_view->setResizeAnchor(QGraphicsView::AnchorViewCenter);
    m_view->setMinimumHeight(160);
    view->zoomChanged = [this] { updateZoomLabel(); };
    view->widthChanged = [this] {
        if (m_timer && columnsForWidth(m_view->width()) != m_columns) {
            m_needsFit = true;
            scheduleUpdate();
        }
    };
    layout->addWidget(m_view, 1);
    layout->addLayout(toolbar);

    auto *timePanel = new QFrame(this);
    m_timePanel = timePanel;
    timePanel->setObjectName("Panel");
    auto *timeLayout = new QVBoxLayout(timePanel);
    timeLayout->setContentsMargins(8, 6, 8, 6);
    timeLayout->setSpacing(4);
    auto *timeHeading = new QHBoxLayout;
    m_timeLabel = plainLabel(timePanel, "MapReplayTime");
    timeHeading->addWidget(m_timeLabel, 1);
    timeLayout->addLayout(timeHeading);
    auto *timeControls = new QHBoxLayout;
    m_previous = new QPushButton(QStringLiteral("◀"), timePanel);
    m_previous->setAccessibleName(trMap("Önceki kayıt"));
    m_previous->setToolTip(trMap("Önceki kayıt"));
    m_next = new QPushButton(QStringLiteral("▶"), timePanel);
    m_next->setAccessibleName(trMap("Sonraki kayıt"));
    m_next->setToolTip(trMap("Sonraki kayıt"));
    m_play = new QPushButton(trMap("Oynat"), timePanel);
    m_play->setObjectName("MapReplayPlay");
    m_timeSlider = new QSlider(Qt::Horizontal, timePanel);
    m_timeSlider->setObjectName("MapReplayTimeline");
    m_timeSlider->setAccessibleName(trMap("Tarama zaman çizelgesi"));
    m_timeSlider->setRange(0, 0);
    m_timeSlider->setTickPosition(QSlider::TicksBelow);
    m_timeSlider->setTickInterval(1);
    m_replayFilter = new QComboBox(timePanel);
    m_replayFilter->setObjectName("MapReplayFilter");
    m_replayFilter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_replayFilter->setMinimumContentsLength(12);
    m_replayFilter->setAccessibleName(trMap("Geçmiş cihaz filtresi"));
    for (const auto &option : ReplayFilters)
        m_replayFilter->addItem(trMap(option.label), int(option.filter));
    timeControls->addWidget(m_previous);
    timeControls->addWidget(m_play);
    timeControls->addWidget(m_timeSlider, 1);
    timeControls->addWidget(m_next);
    timeControls->addWidget(m_replayFilter);
    timeLayout->addLayout(timeControls);
    m_replaySummary = plainLabel(timePanel, "MapReplaySummary");
    timeLayout->addWidget(m_replaySummary);
    layout->addWidget(timePanel);
    timePanel->hide();

    m_playback = new QTimer(this);
    m_playback->setInterval(1200);
    connect(m_timeSlider, &QSlider::valueChanged, this, &NetworkMapPage::applyReplay);
    connect(m_replayFilter, &QComboBox::currentIndexChanged, this, &NetworkMapPage::applyReplay);
    connect(m_previous, &QPushButton::clicked, this, [this] {
        stopPlayback();
        m_timeSlider->setValue(m_timeSlider->value() - 1);
    });
    connect(m_next, &QPushButton::clicked, this, [this] {
        stopPlayback();
        m_timeSlider->setValue(m_timeSlider->value() + 1);
    });
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_playback->isActive()) { stopPlayback(); return; }
        if (m_timeline.isEmpty()) return;
        if (!isReplay() || m_timeSlider->value() >= m_timeline.size() - 1)
            m_timeSlider->setValue(0);
        m_playback->start();
        updateReplayLabels();
    });
    connect(m_playback, &QTimer::timeout, this, [this] {
        if (!isVisible() || !isReplay() || m_timeSlider->value() >= m_timeline.size() - 1) {
            stopPlayback();
            return;
        }
        m_timeSlider->setValue(m_timeSlider->value() + 1);
        if (m_timeSlider->value() >= m_timeline.size() - 1) stopPlayback();
    });

    m_empty = plainLabel(this, "Subtitle");
    m_empty->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_empty);

    auto *panel = new QFrame(this);
    m_detailsPanel = panel;
    panel->setObjectName("Panel");
    panel->setProperty("mapInspector", true);
    panel->setObjectName("MapInspector");
    auto *detailLayout = new QVBoxLayout(panel);
    detailLayout->setContentsMargins(8, 6, 8, 6);
    detailLayout->setSpacing(4);
    m_details = plainLabel(panel, "MapInspectorText");
    m_details->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *inspectorScroll = new QScrollArea(panel);
    inspectorScroll->setObjectName("MapInspectorScroll");
    inspectorScroll->setWidgetResizable(true);
    inspectorScroll->setFrameShape(QFrame::NoFrame);
    inspectorScroll->setWidget(m_details);
    inspectorScroll->setMinimumHeight(44);
    inspectorScroll->setMaximumHeight(96);
    inspectorScroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    detailLayout->addWidget(inspectorScroll);
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    m_copy = new QPushButton(trMap("IP adresini kopyala"), panel);
    m_open = new QPushButton(trMap("Cihaz ayrıntılarını aç"), panel);
    m_trust = new QPushButton(trMap("Güvenilir işaretle"), panel);
    m_trust->setObjectName("MapTrustDevice");
    actions->addWidget(m_trust);
    connect(m_trust, &QPushButton::clicked, this, &NetworkMapPage::toggleTrust);
    actions->addWidget(m_copy);
    actions->addWidget(m_open);
    auto *dismiss = new QPushButton(QStringLiteral("×"), panel);
    dismiss->setObjectName("MapDismissSelection");
    dismiss->setAccessibleName(trMap("Seçimi kapat"));
    dismiss->setToolTip(trMap("Seçimi kapat"));
    actions->addWidget(dismiss);
    connect(dismiss, &QPushButton::clicked, this, [this] {
        m_scene->clearSelection();
        m_selected.clear();
        updateDetails();
        scheduleUpdate();
    });
    detailLayout->addLayout(actions);
    layout->addWidget(panel);
    panel->hide();

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(120);
    connect(m_timer, &QTimer::timeout, this, &NetworkMapPage::rebuild);
    connect(m_filtersToggle, &QPushButton::toggled, m_filterPanel, &QWidget::setVisible);
    connect(m_historyToggle, &QPushButton::toggled, this, [this](bool checked) {
        if (!checked) {
            stopPlayback();
            m_timeSlider->setValue(m_timeSlider->maximum());
        }
        m_timePanel->setVisible(checked);
    });
    connect(clearFilters, &QPushButton::clicked, this, [this] {
        m_search->clear();
        m_status->setCurrentIndex(0);
        m_group->setCurrentIndex(0);
        updateFilterIndicator();
        scheduleUpdate();
    });
    connect(m_search, &QLineEdit::textChanged, this, [this] { m_needsFit = true; scheduleUpdate(); });
    connect(m_status, &QComboBox::currentIndexChanged, this, [this] {
        updateFilterIndicator();
        m_needsFit = true;
        scheduleUpdate();
    });
    connect(m_performance, &QComboBox::currentIndexChanged, this, [this] {
        updatePerformanceLegend();
        scheduleUpdate();
    });
    connect(m_group, &QComboBox::currentIndexChanged, this, [this] {
        updateFilterIndicator();
        m_needsFit = true;
        scheduleUpdate();
    });
    connect(minus, &QPushButton::clicked, this, [view] { view->zoomBy(1.0 / 1.2); });
    connect(plus, &QPushButton::clicked, this, [view] { view->zoomBy(1.2); });
    connect(fit, &QPushButton::clicked, this, &NetworkMapPage::fitMap);
    connect(reset, &QAction::triggered, this, [this] {
        m_view->resetTransform();
        m_view->centerOn(m_scene->sceneRect().topLeft() + QPointF(m_view->viewport()->width()/2.0,
                                                                 m_view->viewport()->height()/2.0));
        updateZoomLabel();
    });
    connect(save, &QAction::triggered, this, &NetworkMapPage::exportView);
    connect(info, &QAction::triggered, this, [this] {
        QMessageBox::information(this, trMap("Harita hakkında"),
            trMap("Mantıksal keşif haritası · Fiziksel bağlantılar ve ağ geçidi doğrulanmamıştır.")
            + QStringLiteral("\n\n")
            + trMap("N/P: sonraki/önceki cihaz · Enter: ayrıntılar · +/-: yakınlaştırma · 0: sığdır"));
    });
    const auto shortcut = [this](const QKeySequence &key, const std::function<void()> &action) {
        auto *item = new QShortcut(key, m_view);
        item->setContext(Qt::WidgetWithChildrenShortcut);
        connect(item, &QShortcut::activated, this, action);
    };
    shortcut(QKeySequence(Qt::Key_Plus), [view] { view->zoomBy(1.2); });
    shortcut(QKeySequence(Qt::Key_Equal), [view] { view->zoomBy(1.2); });
    shortcut(QKeySequence(Qt::Key_Minus), [view] { view->zoomBy(1.0 / 1.2); });
    shortcut(QKeySequence(Qt::Key_0), [this] { fitMap(); });
    shortcut(QKeySequence(Qt::Key_N), [this] { selectAdjacent(1); });
    shortcut(QKeySequence(Qt::Key_P), [this] { selectAdjacent(-1); });
    shortcut(QKeySequence(Qt::Key_Return), [this] {
        if (!isReplay() && !m_selected.isEmpty()) emit openDeviceRequested(m_selected);
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        m_timer->stop();
        rebuild();
        if (!m_visibleOrder.isEmpty()) {
            selectAddress(m_visibleOrder.first());
            m_view->setFocus();
        }
    });
    connect(m_copy, &QPushButton::clicked, this, [this] {
        if (!m_selected.isEmpty()) QApplication::clipboard()->setText(m_selected);
    });
    connect(m_open, &QPushButton::clicked, this, [this] {
        if (!isReplay() && !m_selected.isEmpty()) emit openDeviceRequested(m_selected);
    });
    connect(m_scan, &QPushButton::clicked, this, &NetworkMapPage::scanRequested);
    connect(m_scene, &QGraphicsScene::selectionChanged, this, [this] {
        if (m_rebuilding) return;
        const auto selected = m_scene->selectedItems();
        m_selected = selected.isEmpty() ? QString() : selected.first()->data(0).toString();
        updateDetails();
    });
    updateReplayLabels();
    rebuild();
}

void NetworkMapPage::setScope(const QHostAddress &network, int prefix, const QSet<QString> &localAddresses, int interfaceIndex)
{
    m_scope = network;
    m_prefix = prefix;
    m_localAddresses = localAddresses;
    m_interfaceIndex = interfaceIndex;
    m_liveSecurityBaseline.clear();
    m_hasLiveSecurityBaseline = false;
    for (const auto &entry : m_historyEntries) {
        if (NetworkTimeMachine::complete(entry) && entry.request.network == network
            && entry.request.prefixLength == prefix && entry.request.interfaceIndex == interfaceIndex) {
            m_liveSecurityBaseline = entry.devices;
            m_hasLiveSecurityBaseline = true;
            break;
        }
    }
    m_detectionHistory = NetworkPerformanceModel::detectionHistory(m_historyEntries, m_scope, m_prefix, m_interfaceIndex);
    updatePerformanceLegend();
    if (!isReplay()) {
        m_needsFit = true;
        const QSignalBlocker block(m_group);
        m_group->setCurrentIndex(0);
    }
    scheduleUpdate();
}

void NetworkMapPage::setHistory(const QVector<HistoryEntry> &entries)
{
    const QString selectedId = m_replayId;
    m_historyEntries = entries;
    m_timeline = NetworkTimeMachine::timeline(entries);
    m_detectionHistory = NetworkPerformanceModel::detectionHistory(m_historyEntries, m_scope, m_prefix, m_interfaceIndex);
    int index = int(m_timeline.size());
    if (!selectedId.isEmpty())
        for (int i = 0; i < m_timeline.size(); ++i)
            if (m_timeline.at(i).id == selectedId) { index = i; break; }
    {
        const QSignalBlocker block(m_timeSlider);
        m_timeSlider->setRange(0, int(m_timeline.size()));
        m_timeSlider->setValue(index);
    }
    if (index == m_timeline.size()) stopPlayback();
    applyReplay();
}

bool NetworkMapPage::isReplay() const
{
    return m_timeSlider && m_timeSlider->value() < m_timeline.size();
}

void NetworkMapPage::stopPlayback()
{
    m_playback->stop();
    updateReplayLabels();
}

void NetworkMapPage::applyReplay()
{
    const bool historical = isReplay();
    if (historical && !m_historyToggle->isChecked()) m_historyToggle->setChecked(true);
    const QString previousId = m_replayId;
    m_replayDevices.clear();
    m_replayAdded.clear();
    m_replayFrame = {};
    m_replayId.clear();
    m_replayDetection = {};
    if (historical) {
        const int index = m_timeSlider->value();
        const auto &entry = m_timeline.at(index);
        m_replayId = entry.id;
        m_replayFrame = NetworkTimeMachine::frame(m_timeline, index);
        for (const auto &d : m_replayFrame.added) m_replayAdded.insert(d.address.toIPv4Address());
        if (!m_replayFrame.comparable) {
            const QSignalBlocker block(m_replayFilter);
            m_replayFilter->setCurrentIndex(0);
        }
        const auto filter = static_cast<MapReplayFilter>(m_replayFilter->currentData().toInt());
        for (const auto &d : NetworkTimeMachine::devices(m_replayFrame, filter))
            m_replayDevices.insert(d.address.toIPv4Address(), d);
        m_replayDetection = NetworkPerformanceModel::detectionHistory(
            m_timeline.mid(0, index + 1), entry.request.network, entry.request.prefixLength,
            entry.request.interfaceIndex);
    }
    if (previousId != m_replayId) {
        m_selected.clear();
        m_focusSelection = false;
        m_needsFit = true;
        const QSignalBlocker block(m_group);
        m_group->setCurrentIndex(0);
    }
    updateReplayLabels();
    updatePerformanceLegend();
    updateSecurityAssessments();
    updateDetails();
    scheduleUpdate();
}

void NetworkMapPage::updateReplayLabels()
{
    const bool historical = isReplay();
    const int index = m_timeSlider->value();
    const int count = int(m_timeline.size());
    m_timeSlider->setEnabled(count > 0);
    m_previous->setEnabled(index > 0);
    m_next->setEnabled(index < count);
    m_play->setEnabled(count > 0);
    m_play->setText(m_playback->isActive() ? trMap("Duraklat") : trMap("Oynat"));
    m_replayFilter->setEnabled(historical && m_replayFrame.comparable);
    m_replayFilter->setVisible(historical);
    m_historyToggle->setText(historical ? trMap("Canlıya dön") : trMap("Geçmiş"));
    m_scan->setVisible(!historical);
    if (!historical) {
        m_timeLabel->setText(trMap("Canlı harita"));
        m_replaySummary->setText(count == 0 ? trMap("Henüz kayıtlı tarama yok.")
            : trMap("%1 kayıt · Geçmişi görmek için zaman çizelgesini kullanın.").arg(count));
        return;
    }
    const auto &entry = m_timeline.at(index);
    m_timeLabel->setText(QStringLiteral("%1/%2 · %3 · %4").arg(index + 1).arg(count)
        .arg(QLocale().toString(entry.startedUtc.toLocalTime(), QLocale::ShortFormat), entry.target));
    QString summary = trMap("Görülen: %1").arg(m_replayFrame.seen.size());
    if (m_replayFrame.comparable)
        summary += QStringLiteral(" · ") + trMap("Yeni: %1 · Artık görülmeyen: %2 · Değişen: %3 · Sayı farkı: %4")
            .arg(m_replayFrame.added.size()).arg(m_replayFrame.missing.size()).arg(m_replayFrame.changed.size())
            .arg(m_replayFrame.seen.size() - m_replayFrame.previousCount);
    else
        summary += QStringLiteral(" · ") + (NetworkTimeMachine::complete(entry)
            ? trMap("Karşılaştırılabilir önceki kayıt yok.") : trMap("Eksik tarama · Değişim karşılaştırması yapılmaz."));
    m_replaySummary->setText(summary);
}

MapPerformanceLayer NetworkMapPage::performanceLayer() const
{
    return securityMode() ? MapPerformanceLayer::Off : static_cast<MapPerformanceLayer>(m_performance->currentData().toInt());
}

bool NetworkMapPage::securityMode() const
{
    return m_performance->currentData().toInt() == SecurityMode;
}

void NetworkMapPage::updateSecurityAssessments()
{
    if (!isReplay()) {
        QVector<Device> scoped;
        for (const auto &d : m_devices)
            if (m_prefix >= 20 && m_prefix <= 30 && d.address.isInSubnet(m_scope, m_prefix))
                scoped.append(d);
        m_security = NetworkSecurityModel::assess(scoped, m_liveSecurityBaseline,
            m_hasLiveSecurityBaseline, m_trusted, m_localAddresses);
        return;
    }
    const int index = m_timeSlider->value();
    const auto &entry = m_timeline.at(index);
    const HistoryEntry *previous = nullptr;
    if (NetworkTimeMachine::complete(entry))
        for (int i = index - 1; i >= 0; --i)
            if (NetworkTimeMachine::complete(m_timeline.at(i)) && NetworkTimeMachine::sameScope(entry, m_timeline.at(i))) {
                previous = &m_timeline.at(i);
                break;
            }
    const bool missing = m_replayFilter->currentData().toInt() == int(MapReplayFilter::Missing);
    m_security = NetworkSecurityModel::assess(missing ? m_replayDevices.values() : entry.devices,
        previous && !missing ? previous->devices : QVector<Device>{}, previous && !missing);
}

void NetworkMapPage::toggleTrust()
{
    if (isReplay() || !securityMode()) return;
    const auto device = m_devices.value(QHostAddress(m_selected).toIPv4Address());
    const auto mac = NetworkSecurityModel::identity(device);
    if (mac.isEmpty()) return;
    if (m_trusted.contains(mac)) m_trusted.remove(mac);
    else m_trusted.insert(mac);
    QStringList saved;
    for (const auto &value : m_trusted) saved.append(value);
    saved.sort();
    QSettings().setValue(QStringLiteral("networkMap/trustedMacs"), saved);
    updateSecurityAssessments();
    updateDetails();
    scheduleUpdate();
}

void NetworkMapPage::updatePerformanceLegend()
{
    QString legend;
    switch (performanceLayer()) {
    case MapPerformanceLayer::Off:
        break;
    case MapPerformanceLayer::Latency:
        legend = trMap("Yeşil ≤20 ms · Sarı ≤100 ms · Kırmızı >100 ms · Gri: ölçüm yok");
        break;
    case MapPerformanceLayer::Reachability:
        legend = trMap("Yeşil: erişilebilir · Gri: bilinmiyor");
        break;
    case MapPerformanceLayer::DetectionRate:
        legend = trMap("Yeşil ≥90% · Sarı ≥60% · Kırmızı <60% · Gri: yetersiz veri")
            + QStringLiteral(" · ") + trMap("%1 tamamlanmış tarama (en az 2)").arg((isReplay() ? m_replayDetection : m_detectionHistory).scans);
        break;
    default:
        legend = trMap("Bu katman için ek ölçüm kaynağı gerekiyor. Gri: ölçüm yok.");
        break;
    }
    if (securityMode()) legend = trMap("Sarı: inceleme sinyali · Yeşil: kullanıcı işareti · Gri: değerlendirilmedi");
    m_performanceLegend->setText(legend);
    m_performanceLegend->setVisible(!legend.isEmpty());
    m_performance->setToolTip(m_performance->currentText());
}

void NetworkMapPage::updateFilterIndicator()
{
    const int active = int(m_status->currentIndex() > 0) + int(m_group->currentIndex() > 0);
    m_filtersToggle->setText(active == 0 ? trMap("Filtreler")
        : trMap("Filtreler (%1)").arg(active));
}

void NetworkMapPage::upsertDevice(const Device &device)
{
    if (device.address.protocol() != QAbstractSocket::IPv4Protocol) return;
    m_devices.insert(device.address.toIPv4Address(), device);
    scheduleUpdate();
}

void NetworkMapPage::clearDevices()
{
    m_devices.clear();
    if (!isReplay()) {
        m_selected.clear();
        m_focusSelection = false;
        m_needsFit = true;
    }
    scheduleUpdate();
}

void NetworkMapPage::setScanning(bool scanning)
{
    m_scanning = scanning;
    scheduleUpdate();
}

void NetworkMapPage::setScanEnabled(bool enabled)
{
    m_scan->setEnabled(enabled);
}

void NetworkMapPage::retranslate()
{
    for (int i = 0; i < m_performance->count(); ++i)
        m_performance->setItemText(i, trMap(Layers[i].label));
    m_performance->setAccessibleName(trMap("Network Performance Heatmap"));
    for (int i = 0; i < m_replayFilter->count(); ++i)
        m_replayFilter->setItemText(i, trMap(ReplayFilters[i].label));
    updateReplayLabels();
    updateFilterIndicator();
    updatePerformanceLegend();
    scheduleUpdate();
    updateDetails();
}

void NetworkMapPage::selectLiveAddress(const QString &ip)
{
    if (!isReplay()) selectAddress(ip);
}

void NetworkMapPage::selectAddress(const QString &ip)
{
    if (m_selected != ip) m_focusSelection = true;
    m_selected = ip;
    if (isVisible()) scheduleUpdate();
    updateDetails();
}

void NetworkMapPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    scheduleUpdate();
}

void NetworkMapPage::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (m_timer && (event->type() == QEvent::StyleChange || event->type() == QEvent::PaletteChange
                    || event->type() == QEvent::LanguageChange))
        scheduleUpdate();
}

void NetworkMapPage::scheduleUpdate()
{
    if (isVisible() && !m_timer->isActive()) m_timer->start();
}

void NetworkMapPage::rebuild()
{
    const QPointF previousCenter = m_view->mapToScene(m_view->viewport()->rect().center());
    const MapColors palette = colors();
    const auto layer = performanceLayer();
    updateSecurityAssessments();
    const int columns = columnsForWidth(m_view->width());
    const qreal groupWidth = columns * NodeWidth + (columns - 1) * Gap + 32;
    m_columns = columns;
    updatePerformanceLegend();
    const bool historical = isReplay();
    const auto &inventory = historical ? m_replayDevices : m_devices;
    const auto scopeAddress = historical ? m_timeline.at(m_timeSlider->value()).request.network : m_scope;
    const int scopePrefix = historical ? m_timeline.at(m_timeSlider->value()).request.prefixLength : m_prefix;
    const auto &detection = historical ? m_replayDetection : m_detectionHistory;
    const auto all = NetworkMapModel::groups(inventory.values(), scopeAddress, scopePrefix);
    const QString previousGroup = m_group->currentData().toString();
    {
        const QSignalBlocker block(m_group);
        m_group->clear();
        m_group->addItem(trMap("Tüm adres grupları"), QString());
        for (const auto &group : all) m_group->addItem(group.cidr(), group.cidr());
        const int index = m_group->findData(previousGroup);
        m_group->setCurrentIndex(index < 0 ? 0 : index);
    }
    updateFilterIndicator();
    const QString groupFilter = m_group->currentData().toString();
    const auto filtered = NetworkMapModel::groups(inventory.values(), scopeAddress, scopePrefix,
        m_search->text(), static_cast<MapStatusFilter>(m_status->currentData().toInt()));

    m_rebuilding = true;
    m_scene->clear();
    m_scene->setBackgroundBrush(palette.canvas);
    m_visibleCount = 0;
    m_visibleOrder.clear();
    qreal y = 12;
    qreal lastBranchY = 0;
    QGraphicsItem *selection = nullptr;
    const QString scope = scopePrefix > 0 ? QStringLiteral("%1/%2").arg(scopeAddress.toString()).arg(scopePrefix) : QString();
    if (!scope.isEmpty()) {
        auto *header = m_scene->addRect(QRectF(0, y, groupWidth, 44), QPen(palette.gold), QBrush(palette.surface));
        header->setZValue(-1);
        sceneText(m_scene, trMap("TARAMA HEDEFİ") + QStringLiteral("  ·  ") + scope, palette.gold, {16, y+11}, 15, true);
        header->setToolTip(trMap("Kesikli çizgiler adres grubu üyeliğini gösterir."));
        y += 60;
    }
    for (const auto &group : filtered) {
        if (!groupFilter.isEmpty() && group.cidr() != groupFilter) continue;
        const int count = int(group.devices.size());
        if (!scope.isEmpty()) {
            // Dashed branches mean address membership only. No peer or gateway edge is inferred.
            QPen membership(palette.gold, 1.5, Qt::DashLine);
            membership.setCosmetic(true);
            lastBranchY = y + 26;
            m_scene->addLine(-28, lastBranchY, 0, lastBranchY, membership);
        }
        const int rows = (count + columns - 1) / columns;
        const qreal height = 44 + rows * (NodeHeight + Gap) + 4;
        auto *background = m_scene->addRect(QRectF(0, y, groupWidth, height), QPen(palette.border), QBrush(palette.surface));
        background->setZValue(-1);
        sceneText(m_scene, group.cidr(), palette.text, {16, y+10}, 15, true);
        sceneText(m_scene, trMap("%1 cihaz").arg(count), palette.muted, {groupWidth-130, y+11}, 12);
        for (int i = 0; i < count; ++i) {
            const Device &device = group.devices.at(i);
            m_visibleOrder.append(device.address.toString());
            const auto filter = static_cast<MapReplayFilter>(m_replayFilter->currentData().toInt());
            const bool missing = historical && filter == MapReplayFilter::Missing;
            const auto reading = missing ? MapPerformanceReading{} : NetworkPerformanceModel::reading(device, layer, detection);
            QString replayStatus;
            QColor replayColor;
            if (historical) {
                if (missing) { replayStatus = trMap("Artık görülmeyen"); replayColor = palette.critical; }
                else if (m_replayFrame.changed.contains(device.address.toIPv4Address())) {
                    replayStatus = trMap("Değişen"); replayColor = palette.warning;
                } else if (filter == MapReplayFilter::Added || m_replayAdded.contains(device.address.toIPv4Address())) {
                    replayStatus = trMap("Yeni görülen"); replayColor = palette.online;
                }
            }
            auto *node = new DeviceNode(device, !historical && m_localAddresses.contains(device.address.toString()),
                palette, layer, reading, replayStatus, replayColor,
                m_security.value(device.address.toIPv4Address()), securityMode());
            node->setPos(16 + (i % columns) * (NodeWidth + Gap), y + 36 + (i / columns) * (NodeHeight + Gap));
            m_scene->addItem(node);
            if (device.address.toString() == m_selected) selection = node;
        }
        m_visibleCount += count;
        y += height + 22;
    }
    if (lastBranchY > 0) {
        QPen membership(palette.gold, 1.5, Qt::DashLine);
        membership.setCosmetic(true);
        m_scene->addLine(-28, 34, 0, 34, membership);
        m_scene->addLine(-28, 34, -28, lastBranchY, membership);
    }
    if (selection) selection->setSelected(true);
    else m_selected.clear();
    m_rebuilding = false;
    m_scene->setSceneRect(QRectF(-48, 0, groupWidth + 68, qMax<qreal>(y + 10, 200)));
    qsizetype total = 0;
    for (const auto &group : all) total += group.devices.size();
    m_count->setText(trMap("%1 / %2 cihaz").arg(m_visibleCount).arg(total));
    const QString mode = historical ? trMap("Geçmiş") : trMap("Canlı harita");
    m_scopeLabel->setText(mode + QStringLiteral(" · ") + (scope.isEmpty() ? trMap("Hedef ağ belirtilmedi") : scope));
    m_empty->setVisible(m_visibleCount == 0);
    m_empty->setText(inventory.isEmpty()
        ? (m_scanning && !historical ? trMap("Tarama sürüyor…") : trMap("Henüz cihaz bulunamadı"))
        : trMap("Eşleşen cihaz bulunamadı"));
    if (m_needsFit && m_visibleCount > 0 && isVisible()) {
        // Avoid automatic extreme zoom-out for large inventories. Fit is still available.
        fitMap();
        if (m_view->transform().m11() < 0.4) {
            m_view->resetTransform();
            static_cast<MapView *>(m_view)->zoomBy(0.6);
            m_view->centerOn(QPointF(groupWidth/2, 250));
        }
        m_needsFit = false;
    } else if (!m_needsFit) {
        m_view->centerOn(previousCenter);
    }
    if (m_focusSelection && selection) m_view->ensureVisible(selection, 30, 30);
    m_focusSelection = false;
    updateZoomLabel();
    updateDetails();
}

void NetworkMapPage::updateDetails()
{
    QHostAddress ip;
    const bool valid = ip.setAddress(m_selected) && ip.protocol() == QAbstractSocket::IPv4Protocol;
    const bool historical = isReplay();
    const auto &inventory = historical ? m_replayDevices : m_devices;
    const auto it = valid ? inventory.constFind(ip.toIPv4Address()) : inventory.cend();
    const bool hasDevice = it != inventory.cend();
    m_open->setEnabled(hasDevice && !historical);
    m_trust->setVisible(hasDevice && !historical && securityMode());
    m_trust->setEnabled(hasDevice && !historical && !NetworkSecurityModel::identity(it.value()).isEmpty());
    m_open->setVisible(!historical);
    m_copy->setEnabled(hasDevice);
    m_detailsPanel->setVisible(hasDevice);
    if (!hasDevice) {
        m_details->setText(trMap("Ayrıntıları görmek için bir cihaz seçin."));
        return;
    }
    const Device &d = it.value();
    const bool missing = historical && m_replayFilter->currentData().toInt() == int(MapReplayFilter::Missing);
    const QString status = missing ? trMap("Artık görülmeyen") : d.reachability == DeviceReachability::Reachable ? trMap("Çevrimiçi") : trMap("Bilinmiyor");
    const auto value = [](const QString &text) { return text.isEmpty() ? QStringLiteral("—") : text; };
    const QString identity = QStringLiteral("%1  ·  %2%3").arg(d.address.toString(), status,
        !historical && m_localAddresses.contains(d.address.toString()) ? QStringLiteral("  ·  ") + trMap("Bu cihaz") : QString());
    const QString addresses = QStringLiteral("%1: %2   ·   %3: %4").arg(
        trMap("ANA MAKİNE ADI"), value(d.hostname), trMap("MAC ADRESİ"), value(d.macAddress));
    const QString metadata = QStringLiteral("%1: %2   ·   %3: %4").arg(
        trMap("ÜRETİCİ"), value(d.vendor), trMap("GECİKME"),
        d.latencyMs ? QStringLiteral("%1 ms").arg(*d.latencyMs,0,'f',1) : QStringLiteral("—"));
    QString details = identity + QLatin1Char('\n') + addresses + QLatin1Char('\n') + metadata;
    const auto layer = performanceLayer();
    if (layer != MapPerformanceLayer::Off)
        details += QLatin1Char('\n') + m_performance->currentText() + QStringLiteral(": ")
            + readingText(layer, missing ? MapPerformanceReading{} : NetworkPerformanceModel::reading(d, layer,
                historical ? m_replayDetection : m_detectionHistory));
    if (historical) {
        details += QLatin1Char('\n') + trMap("Geçmiş kayıt · Canlı durum değildir.");
        if (!missing) {
            const auto change = m_replayFrame.changed.constFind(d.address.toIPv4Address());
            if (change != m_replayFrame.changed.cend()) {
                if (change->ipChanged)
                    details += QLatin1Char('\n') + trMap("IP değişimi: %1 → %2")
                        .arg(change->previous.address.toString(), change->current.address.toString());
                if (change->hostnameChanged)
                    details += QLatin1Char('\n') + trMap("Ana makine adı değişimi: %1 → %2")
                        .arg(value(change->previous.hostname), value(change->current.hostname));
                if (change->latencyDeltaMs)
                    details += QLatin1Char('\n') + trMap("Gecikme farkı: %1 ms").arg(*change->latencyDeltaMs, 0, 'f', 1);
                if (change->reachabilityChanged)
                    details += QLatin1Char('\n') + trMap("Erişilebilirlik gözlemi değişti.");
            }
        }
    }
    const auto assessment = m_security.value(d.address.toIPv4Address(), NetworkSecurityModel::classify(d, !historical && m_localAddresses.contains(d.address.toString())));
    details += QLatin1Char('\n') + kindText(assessment.kind) + QStringLiteral(" · ") + confidenceText(assessment.confidence);
    if (assessment.localAddressEvidence) details += QStringLiteral(" · ") + trMap("Bu cihaz");
    if (securityMode()) {
        details += QLatin1Char('\n') + securitySignals(assessment).join(QStringLiteral(" · "));
        if (assessment.hostnameEvidence) details += QStringLiteral(" · ") + trMap("Ana makine adı kanıtı");
        if (assessment.vendorEvidence) details += QStringLiteral(" · ") + trMap("Üretici kanıtı");
    }
    m_trust->setText(assessment.trusted ? trMap("Güven işaretini kaldır") : trMap("Güvenilir işaretle"));
    m_details->setText(details);
}

void NetworkMapPage::fitMap()
{
    m_view->resetTransform();
    m_view->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    if (m_view->transform().m11() > 3.0)
        static_cast<MapView *>(m_view)->zoomBy(1.0);
    updateZoomLabel();
}

void NetworkMapPage::updateZoomLabel()
{
    const qreal percent = m_view->transform().m11() * 100;
    m_zoom->setText(QStringLiteral("%1%").arg(percent, 0, 'f', percent < 1 ? 2 : 0));
}

void NetworkMapPage::exportView()
{
    QString path = QFileDialog::getSaveFileName(this, trMap("PNG kaydet"), QStringLiteral("leoradar-map.png"), trMap("PNG dosyası (*.png)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) path += QStringLiteral(".png");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !m_view->viewport()->grab().save(&file, "PNG") || !file.commit())
        QMessageBox::warning(this, trMap("Dışa aktarma başarısız"), file.errorString());
}

void NetworkMapPage::selectAdjacent(int direction)
{
    if (m_visibleOrder.isEmpty()) return;
    const qsizetype count = m_visibleOrder.size();
    const qsizetype current = m_visibleOrder.indexOf(m_selected);
    const qsizetype next = current < 0 ? (direction > 0 ? 0 : count - 1)
        : (current + direction + count) % count;
    selectAddress(m_visibleOrder.at(next));
}
