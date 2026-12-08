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
#include <QFontMetrics>
#include <QGraphicsItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsPixmapItem>
#include <QImageReader>
#include <QImage>
#include <QInputDialog>
#include <QStandardPaths>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QNetworkInterface>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLineF>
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
constexpr int PhysicalMode = 101;
constexpr int TopologyMode = 102;
struct LayerOption { int mode; const char *label; };
constexpr LayerOption Layers[] = {
    {int(MapPerformanceLayer::Off), "Standart harita"},
    {SecurityMode, "Cihaz ve güvenlik"},
    {PhysicalMode, "Fiziksel konum"},
    {TopologyMode, "Akıllı ağ topolojisi"},
    {int(MapPerformanceLayer::Latency), "Gecikme (ICMP)"},
    {int(MapPerformanceLayer::Reachability), "Erişilebilirlik"},
    {int(MapPerformanceLayer::DetectionRate), "Geçmiş IP tespit oranı"}
};

QString topologyEvidenceText(TopologyEvidence evidence)
{
    switch (evidence) {
    case TopologyEvidence::Route: return trMap("Yerel varsayılan rota");
    case TopologyEvidence::WifiAssociation: return trMap("Wi-Fi bağlantısı");
    case TopologyEvidence::Lldp: return QStringLiteral("LLDP");
    case TopologyEvidence::Cdp: return QStringLiteral("CDP");
    case TopologyEvidence::SwitchFdb: return trMap("Switch FDB gözlemi");
    case TopologyEvidence::Stale: return trMap("Eski bağlantı gözlemi");
    case TopologyEvidence::Logical: return trMap("Mantıksal ağ üyeliği");
    }
    return {};
}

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
        if (device.notObservedInLatestScan) setToolTip(toolTip()+QStringLiteral(" · ")+trMap("Son turda görülmedi"));
        if (m_layer != MapPerformanceLayer::Off) {
            setData(1, readingText(m_layer, m_reading));
            setData(2, int(m_reading.level));
            setToolTip(toolTip() + QStringLiteral(" · ") + readingText(m_layer, m_reading).toHtmlEscaped());
        }
    }

    QRectF boundingRect() const override { return QRectF(-2, -2, NodeWidth + 4, NodeHeight + 4); }

    std::function<void(QPointF)> positionDropped;
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override
    {
        m_pressPosition = pos();
        QGraphicsItem::mousePressEvent(event);
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override
    {
        QGraphicsItem::mouseReleaseEvent(event);
        if (positionDropped && QLineF(m_pressPosition, pos()).length() > 2)
            positionDropped(mapToScene(QPointF(NodeWidth/2, NodeHeight/2)));
    }
public:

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
        const QString state = m_device.notObservedInLatestScan ? trMap("Son turda görülmedi") :
            m_security ? securitySignals(m_assessment).first() : !m_replayStatus.isEmpty() ? m_replayStatus : online ? trMap("Çevrimiçi") : trMap("Bilinmiyor");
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
    QPointF m_pressPosition;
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

NetworkMapPage::NetworkMapPage(QWidget *parent, const QString &physicalStoragePath)
    : QWidget(parent), m_physicalStoragePath(physicalStoragePath)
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
    m_performance->setAccessibleName(trMap("Harita modu"));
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

    m_physicalPanel = new QWidget(this);
    m_physicalPanel->setObjectName("MapPhysicalControls");
    auto *physicalControls = new QHBoxLayout(m_physicalPanel);
    physicalControls->setContentsMargins(0,0,0,0);
    m_floorSelector = new QComboBox(m_physicalPanel);
    m_floorSelector->setObjectName("MapFloorSelector");
    m_floorSelector->setAccessibleName(trMap("Kat seç"));
    m_floorSelector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_floorSelector->setMinimumContentsLength(12);
    physicalControls->addWidget(m_floorSelector, 1);
    m_addFloor = new QPushButton(trMap("Kat ekle"), m_physicalPanel);
    m_addFloor->setObjectName("MapAddFloor");
    physicalControls->addWidget(m_addFloor);
    m_floorMenu = new QToolButton(m_physicalPanel);
    m_floorMenu->setText(QStringLiteral("⋯"));
    m_floorMenu->setAccessibleName(trMap("Kat seçenekleri"));
    m_floorMenu->setToolTip(trMap("Kat seçenekleri"));
    m_floorMenu->setPopupMode(QToolButton::InstantPopup);
    auto *floorMenu = new QMenu(m_floorMenu);
    floorMenu->addAction(trMap("Kat planı yükle"), this, &NetworkMapPage::importFloorImage);
    floorMenu->addAction(trMap("Katı yeniden adlandır"), this, &NetworkMapPage::renamePhysicalFloor);
    floorMenu->addAction(trMap("Katı sil"), this, &NetworkMapPage::removePhysicalFloor);
    floorMenu->addSeparator();
    floorMenu->addAction(trMap("Router ölçüm kaynağı"), this, &NetworkMapPage::configureRouterLocation);
    m_floorMenu->setMenu(floorMenu);
    physicalControls->addWidget(m_floorMenu);
    m_locationDiagnostics=new QPushButton(trMap("Ölçüm durumu"),m_physicalPanel);
    m_locationDiagnostics->setObjectName("MapLocationDiagnostics");
    physicalControls->addWidget(m_locationDiagnostics);
    connect(m_locationDiagnostics,&QPushButton::clicked,this,&NetworkMapPage::showLocationDiagnostics);
    layout->addWidget(m_physicalPanel);
    m_physicalPanel->hide();
    loadPhysicalMap();
    QFile routerConfig(QDir(physicalDirectory()).filePath(QStringLiteral("router.json")));
    if (routerConfig.open(QIODevice::ReadOnly) && routerConfig.size() <= 4096) {
        const auto object=QJsonDocument::fromJson(routerConfig.readAll()).object();
        const auto target=object.value("target").toString();
        static const QRegularExpression valid(QStringLiteral("^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,31}@[a-zA-Z0-9][a-zA-Z0-9.-]{0,252}$"));
        if (valid.match(target).hasMatch()) m_routerTarget=target;
    }
    refreshFloors();
    connect(m_addFloor, &QPushButton::clicked, this, &NetworkMapPage::addPhysicalFloor);
    connect(m_floorSelector, &QComboBox::currentIndexChanged, this, [this] {
        loadFloorImage();
        refreshPhysicalControls();
        m_needsFit = true;
        scheduleUpdate();
        updateDetails();
    });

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
    m_room = new QPushButton(trMap("Oda adı"), panel);
    m_room->setObjectName("MapPhysicalRoom");
    m_unplace = new QPushButton(trMap("Konumu kaldır"), panel);
    m_unplace->setObjectName("MapPhysicalUnplace");
    actions->addWidget(m_room);
    actions->addWidget(m_unplace);
    connect(m_room, &QPushButton::clicked, this, &NetworkMapPage::editPhysicalRoom);
    connect(m_unplace, &QPushButton::clicked, this, &NetworkMapPage::clearPhysicalPlacement);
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
    m_locationTimer = new QTimer(this);
    m_locationTimer->setInterval(5000);
    connect(m_locationTimer, &QTimer::timeout, this, &NetworkMapPage::refreshAutomaticLocation);
    m_locationTimer->start();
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
        refreshPhysicalControls();
        const int mode=m_performance->currentData().toInt();
        if (mode!=m_previousMode && (mode>=PhysicalMode || m_previousMode>=PhysicalMode)) m_needsFit=true;
        m_previousMode=mode;
        if (measurementMode()) refreshAutomaticLocation();
        updateDetails();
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
        if (measurementMode()) scheduleUpdate();
    });
    updateReplayLabels();
    refreshPhysicalControls();
    rebuild();
}

NetworkMapPage::~NetworkMapPage()
{
    // QWidget destroys child widgets after derived members have been destroyed.
    // A selected graphics item emits selectionChanged during scene destruction.
    // Disconnect all child-to-page callbacks while the derived object is alive.
    m_rebuilding=true;
    if (m_timer) m_timer->stop();
    if (m_locationTimer) m_locationTimer->stop();
    if (m_playback) m_playback->stop();
    if (m_view) {
        auto *view=static_cast<MapView *>(m_view);
        view->zoomChanged={};
        view->widthChanged={};
    }
    for (auto *child:findChildren<QObject *>())
        disconnect(child,nullptr,this,nullptr);
    if (m_scene) m_scene->clear();

    if (m_topologyProcess) {
        disconnect(m_topologyProcess,nullptr,this,nullptr);
        m_topologyProcess->kill();
        m_topologyProcess->waitForFinished(1000);
    }
    if (m_routerProcess) {
        disconnect(m_routerProcess,nullptr,this,nullptr);
        m_routerProcess->kill();
        m_routerProcess->waitForFinished(1000);
    }
    if (m_wirelessProcess) {
        disconnect(m_wirelessProcess,nullptr,this,nullptr);
        m_wirelessProcess->kill();
        m_wirelessProcess->waitForFinished(1000);
    }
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
    refreshPhysicalControls();
    if (measurementMode() && !isReplay()) refreshAutomaticLocation();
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
    return (securityMode() || measurementMode()) ? MapPerformanceLayer::Off : static_cast<MapPerformanceLayer>(m_performance->currentData().toInt());
}

bool NetworkMapPage::securityMode() const
{
    return m_performance->currentData().toInt() == SecurityMode;
}

bool NetworkMapPage::topologyMode() const
{
    return m_performance->currentData().toInt()==TopologyMode;
}

bool NetworkMapPage::measurementMode() const
{
    return physicalMode() || topologyMode();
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
    if (physicalMode()) {
        int estimated=0, measured=0;
        for (const auto &d:m_devices) {
            if (!d.address.isInSubnet(m_scope,m_prefix)) continue;
            const auto mac=NetworkSecurityModel::identity(d);
            if (m_stationSignals.contains(mac) || m_anchorSignals.contains(mac) || m_routerAssociations.contains(mac)
                || m_localLinks.contains(d.address.toString())) ++measured;
            if (!m_physical.location(d) && !m_security.value(d.address.toIPv4Address()).multipleAddresses
                && m_autoLocations.contains(mac) && m_physical.hasFloor(m_autoLocations.value(mac).floorId)) ++estimated;
        }
        legend = isReplay() ? trMap("Geçmiş fiziksel konum kaydedilmedi.")
            : !m_physicalWritable ? trMap("Kat planı okunamadı. Kayıtlar korunuyor.")
            : trMap("Otomatik konum: %1 · Wi-Fi ölçümü: %2").arg(estimated).arg(measured)
              + QStringLiteral(" · ") + (m_routerTarget.isEmpty() ? trMap("Router ölçümü yapılandırılmadı") : m_routerStatus);
        if (!isReplay() && m_physicalWritable && m_routerTarget.isEmpty())
            legend += QStringLiteral(" · ") + trMap("Kat seçeneklerinden ölçüm kaynağı ekleyin.");
    }
    if (topologyMode()) legend = isReplay() ? trMap("Geçmişte yalnızca mantıksal ağ üyeliği kaydedildi.")
        : trMap("Düz: gözlemlenen ilişki · Kesikli: mantıksal veya FDB · Gri: eski gözlem");
    if (measurementMode()) legend = trMap("Deneysel") + QStringLiteral(" · ") + legend;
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

void NetworkMapPage::removeDevice(const QHostAddress &address)
{
    if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isNull())
        return;

    m_devices.remove(address.toIPv4Address());
    if (!isReplay() && m_selected == address.toString()) {
        m_selected.clear();
        m_focusSelection = false;
    }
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
    refreshPhysicalControls();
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
    if (measurementMode() && m_locationTimer) refreshAutomaticLocation();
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
    // A refresh must not destroy the graphics item currently being dragged.
    if (m_scene->mouseGrabberItem()) { m_timer->start(); return; }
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

    if (topologyMode()) {
        rebuildTopology(all,filtered,groupFilter,scopeAddress,scopePrefix);
        return;
    }
    if (physicalMode()) {
        qsizetype total = 0;
        for (const auto &group : all) total += group.devices.size();
        rebuildPhysical(filtered, groupFilter, total);
        return;
    }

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
    const bool canEditLocation = hasDevice && !historical && physicalMode() && m_physicalWritable
        && !m_security.value(ip.toIPv4Address()).multipleAddresses;
    const auto location = hasDevice && !historical ? m_physical.location(it.value()) : std::nullopt;
    m_room->setVisible(canEditLocation && location.has_value());
    m_unplace->setVisible(canEditLocation && location.has_value());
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
    const QString status = missing ? trMap("Artık görülmeyen") : d.notObservedInLatestScan ? trMap("Son turda görülmedi") :
        d.reachability == DeviceReachability::Reachable ? trMap("Çevrimiçi") : trMap("Bilinmiyor");
    const auto value = [](const QString &text) { return text.isEmpty() ? QStringLiteral("—") : text; };
    const QString identity = QStringLiteral("%1  ·  %2%3").arg(d.address.toString(), status,
        !historical && m_localAddresses.contains(d.address.toString()) ? QStringLiteral("  ·  ") + trMap("Bu cihaz") : QString());
    const QString addresses = QStringLiteral("%1: %2   ·   %3: %4").arg(
        trMap("ANA MAKİNE ADI"), value(d.hostname), trMap("MAC ADRESİ"), value(d.macAddress));
    const QString metadata = QStringLiteral("%1: %2   ·   %3: %4").arg(
        trMap("ÜRETİCİ"), value(d.vendor), trMap("GECİKME"),
        d.latencyMs ? QStringLiteral("%1 ms").arg(*d.latencyMs,0,'f',1) : QStringLiteral("—"));
    QString details = identity + QLatin1Char('\n') + addresses + QLatin1Char('\n') + metadata;
    if (!historical && d.lastObservedUtc.isValid())
        details+=QLatin1Char('\n')+trMap("Son gözlem: %1").arg(d.lastObservedUtc.toLocalTime().toString(Qt::ISODate));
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
    if (topologyMode()) {
        for (const auto &link:m_topology.links) {
            const auto ipText=d.address.toString();
            if (link.from!=ipText && link.to!=ipText) continue;
            const auto peer=link.from==ipText?link.to:link.from;
            details+=QLatin1Char('\n')+topologyEvidenceText(link.evidence)+QStringLiteral(" · ")
                +m_topology.infrastructure.value(peer,peer);
            if (!link.detail.isEmpty()) details+=QStringLiteral(" · ")+link.detail;
        }
    }
    if (physicalMode() && !historical) {
        const auto mac = NetworkSecurityModel::identity(d);
        const auto estimate = m_autoLocations.constFind(mac);
        const bool automatic = !assessment.multipleAddresses && estimate != m_autoLocations.cend()
            && m_physical.hasFloor(estimate->floorId);
        if (location && !assessment.multipleAddresses) {
            QString floorName;
            for (const auto &floor : m_physical.floors)
                if (floor.id == location->floorId) floorName = floor.name;
            details += QLatin1Char('\n') + trMap("Elle yerleştirildi") + QStringLiteral(" · ") + floorName;
            if (!location->room.isEmpty()) details += QStringLiteral(" · ") + location->room;
        } else if (automatic) {
            QString floorName;
            for (const auto &floor : m_physical.floors)
                if (floor.id == estimate->floorId) floorName = floor.name;
            details += QLatin1Char('\n') + trMap("Otomatik tahmin") + QStringLiteral(" · ") + floorName
                + QStringLiteral(" · ") + trMap("%1 referans · Ölçüm uyumsuzluğu %2 m")
                    .arg(estimate->anchors).arg(estimate->residualMeters,0,'f',2);
        } else {
            details += QLatin1Char('\n') + trMap("Konum bilinmiyor");
            if (NetworkSecurityModel::identity(d).isEmpty())
                details += QStringLiteral(" · ") + trMap("Konum kaydı için MAC adresi gerekir.");
        }
        const auto signal=locationSignalText(mac);
        const auto link=localLinkText(d.address.toString());
        if (!signal.isEmpty()) details += QLatin1Char('\n') + signal;
        if (!link.isEmpty()) details += QLatin1Char('\n') + link;
        if (m_anchorSignals.contains(mac))
            details += QStringLiteral(" · ") + trMap("%1 ölçüm noktası").arg(m_anchorSignals.value(mac).anchors);
        if (!automatic && !signal.isEmpty())
            details += QStringLiteral(" · ") + trMap("Tek sinyalden koordinat hesaplanamaz.");
        if (!automatic && !location && !assessment.multipleAddresses && m_rangeHints.contains(mac))
            details += QLatin1Char('\n') + trMap("%1 mesafe ölçümü · Çemberler kesin konum değildir.").arg(m_rangeHints.value(mac).size());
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

bool NetworkMapPage::physicalMode() const
{
    return m_performance->currentData().toInt() == PhysicalMode;
}

QString NetworkMapPage::physicalDirectory() const
{
    if (!m_physicalStoragePath.isEmpty()) return m_physicalStoragePath;
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("physical-map"));
}

QString NetworkMapPage::currentFloor() const
{
    return m_floorSelector->currentData().toString();
}

void NetworkMapPage::loadPhysicalMap()
{
    QFile file(QDir(physicalDirectory()).filePath(QStringLiteral("layout.json")));
    if (!file.exists()) return;
    if (!file.open(QIODevice::ReadOnly) || file.size() > 4 * 1024 * 1024) {
        m_physicalWritable = false;
        return;
    }
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    const auto model = error.error == QJsonParseError::NoError && document.isObject()
        ? PhysicalMap::fromJson(document.object()) : std::nullopt;
    if (model) m_physical = *model;
    else m_physicalWritable = false;
}

bool NetworkMapPage::savePhysicalMap(const PhysicalMap &map)
{
    if (!m_physicalWritable || !QDir().mkpath(physicalDirectory())) {
        QMessageBox::warning(this, trMap("Fiziksel konum"), trMap("Kat planı kaydedilemedi."));
        return false;
    }
    QSaveFile file(QDir(physicalDirectory()).filePath(QStringLiteral("layout.json")));
    const auto bytes = QJsonDocument(map.toJson()).toJson(QJsonDocument::Compact);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        QMessageBox::warning(this, trMap("Fiziksel konum"), trMap("Kat planı kaydedilemedi."));
        return false;
    }
    m_physical = map;
    return true;
}

void NetworkMapPage::refreshFloors(const QString &preferred)
{
    const QString selection = preferred.isEmpty() ? currentFloor() : preferred;
    const QSignalBlocker blocker(m_floorSelector);
    m_floorSelector->clear();
    for (const auto &floor : m_physical.floors) m_floorSelector->addItem(floor.name, floor.id);
    const int index = m_floorSelector->findData(selection);
    if (index >= 0) m_floorSelector->setCurrentIndex(index);
    loadFloorImage();
}

void NetworkMapPage::refreshPhysicalControls()
{
    const bool livePhysical = physicalMode() && !isReplay();
    m_physicalPanel->setVisible(measurementMode() && !isReplay());
    m_floorSelector->setVisible(livePhysical);
    m_addFloor->setVisible(livePhysical);
    // Keep router configuration and measurement diagnostics accessible in topology.
    for (auto *action:m_floorMenu->menu()->actions()) {
        if (action->isSeparator()) { action->setVisible(livePhysical); continue; }
        if (action!=m_floorMenu->menu()->actions().last()) action->setVisible(livePhysical);
    }
    m_addFloor->setEnabled(m_physicalWritable && m_physical.floors.size() < PhysicalMap::MaximumFloors);
    m_floorSelector->setEnabled(!m_physical.floors.isEmpty());
    m_floorMenu->setEnabled(m_physicalWritable);
}

void NetworkMapPage::loadFloorImage()
{
    m_floorImage = QPixmap();
    if (currentFloor().isEmpty()) return;
    const QString path = QDir(physicalDirectory()).filePath(currentFloor() + QStringLiteral(".png"));
    QImageReader reader(path);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > 4096 || size.height() > 4096) return;
    m_floorImage = QPixmap::fromImage(reader.read());
}

void NetworkMapPage::addPhysicalFloor()
{
    if (!physicalMode() || isReplay() || !m_physicalWritable) return;
    bool ok = false;
    const auto name = QInputDialog::getText(this, trMap("Kat ekle"), trMap("Kat adı"), QLineEdit::Normal, {}, &ok);
    if (!ok) return;
    auto next = m_physical;
    const auto id = next.addFloor(name);
    if (id.isEmpty() || !savePhysicalMap(next)) return;
    refreshFloors(id);
    refreshPhysicalControls();
    m_needsFit = true;
    scheduleUpdate();
}

void NetworkMapPage::renamePhysicalFloor()
{
    if (!physicalMode() || isReplay() || currentFloor().isEmpty()) return;
    bool ok = false;
    const auto name = QInputDialog::getText(this, trMap("Katı yeniden adlandır"), trMap("Kat adı"),
        QLineEdit::Normal, m_floorSelector->currentText(), &ok);
    auto next = m_physical;
    if (!ok || !next.renameFloor(currentFloor(), name) || !savePhysicalMap(next)) return;
    refreshFloors();
    scheduleUpdate();
}

void NetworkMapPage::removePhysicalFloor()
{
    if (!physicalMode() || isReplay() || currentFloor().isEmpty()) return;
    if (QMessageBox::question(this, trMap("Katı sil"),
        trMap("Bu kat ve cihaz konumları silinsin mi?")) != QMessageBox::Yes) return;
    const QString id = currentFloor();
    auto next = m_physical;
    if (!next.removeFloor(id) || !savePhysicalMap(next)) return;
    QFile::remove(QDir(physicalDirectory()).filePath(id + QStringLiteral(".png")));
    refreshFloors();
    refreshPhysicalControls();
    m_needsFit = true;
    scheduleUpdate();
}

void NetworkMapPage::importFloorImage()
{
    if (!physicalMode() || isReplay() || currentFloor().isEmpty() || !m_physicalWritable) return;
    const QString path = QFileDialog::getOpenFileName(this, trMap("Kat planı yükle"), {},
        trMap("Kat planı görselleri (*.png *.jpg *.jpeg *.svg)"));
    if (path.isEmpty()) return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    if (QFileInfo(path).size() > 20 * 1024 * 1024 || !sourceSize.isValid()
        || sourceSize.width() > 12000 || sourceSize.height() > 12000) {
        QMessageBox::warning(this, trMap("Kat planı yükle"), trMap("Görsel okunamadı veya çok büyük."));
        return;
    }
    if (sourceSize.width() > 4096 || sourceSize.height() > 4096)
        reader.setScaledSize(sourceSize.scaled(4096,4096,Qt::KeepAspectRatio));
    const auto image = reader.read();
    if (image.isNull() || image.width() > 4096 || image.height() > 4096) {
        QMessageBox::warning(this, trMap("Kat planı yükle"), trMap("Görsel okunamadı veya çok büyük."));
        return;
    }
    if (!m_floorImage.isNull() && QMessageBox::question(this, trMap("Kat planı yükle"),
        trMap("Plan değiştirilsin mi? Mevcut işaretlerin konumlarını kontrol edin.")) != QMessageBox::Yes) return;
    QSaveFile file(QDir(physicalDirectory()).filePath(currentFloor() + QStringLiteral(".png")));
    if (!QDir().mkpath(physicalDirectory()) || !file.open(QIODevice::WriteOnly)
        || !image.save(&file,"PNG") || !file.commit()) {
        QMessageBox::warning(this,trMap("Fiziksel konum"),trMap("Kat planı kaydedilemedi."));
        return;
    }
    m_floorImage = QPixmap::fromImage(image);
    m_needsFit = true;
    scheduleUpdate();
}

void NetworkMapPage::editPhysicalRoom()
{
    if (!physicalMode() || isReplay()) return;
    const auto d = m_devices.value(QHostAddress(m_selected).toIPv4Address());
    const auto location = m_physical.location(d);
    if (!location || m_security.value(d.address.toIPv4Address()).multipleAddresses) return;
    bool ok = false;
    const auto room = QInputDialog::getText(this,trMap("Oda adı"),trMap("Oda adı"),QLineEdit::Normal,location->room,&ok);
    auto next = m_physical;
    if (ok && next.place(d,location->floorId,location->position,room) && savePhysicalMap(next)) {
        updateDetails();
        scheduleUpdate();
    }
}

void NetworkMapPage::clearPhysicalPlacement()
{
    if (!physicalMode() || isReplay()) return;
    const auto d = m_devices.value(QHostAddress(m_selected).toIPv4Address());
    if (m_security.value(d.address.toIPv4Address()).multipleAddresses) return;
    auto next = m_physical;
    if (next.unplace(d) && savePhysicalMap(next)) { updateDetails(); scheduleUpdate(); }
}

void NetworkMapPage::dropPhysicalDevice(const QString &ip, QPointF center)
{
    if (!physicalMode() || isReplay() || !m_physicalWritable || !m_floorRect.contains(center)
        || currentFloor().isEmpty()) { scheduleUpdate(); return; }
    const auto d = m_devices.value(QHostAddress(ip).toIPv4Address());
    if (m_security.value(d.address.toIPv4Address()).multipleAddresses) { scheduleUpdate(); return; }
    const QPointF normalized((center.x()-m_floorRect.left())/m_floorRect.width(),
        (center.y()-m_floorRect.top())/m_floorRect.height());
    const auto old = m_physical.location(d);
    auto next = m_physical;
    if (next.place(d,currentFloor(),normalized,old && old->floorId == currentFloor() ? old->room : QString()))
        savePhysicalMap(next);
    scheduleUpdate();
}

void NetworkMapPage::rebuildPhysical(const QVector<NetworkMapGroup> &groups, const QString &groupFilter, qsizetype total)
{
    const QPointF previousCenter = m_view->mapToScene(m_view->viewport()->rect().center());
    const auto palette = colors();
    const bool historical = isReplay();
    const auto floor = historical ? QString() : currentFloor();
    const bool hasFloor = !floor.isEmpty();
    m_rebuilding = true;
    m_scene->clear();
    m_scene->setBackgroundBrush(palette.canvas);
    m_visibleOrder.clear();
    m_visibleCount = 0;
    m_floorRect = QRectF();
    QGraphicsItem *selection = nullptr;
    constexpr qreal width = 900;
    qreal y = 14;
    if (hasFloor) {
        sceneText(m_scene,m_floorSelector->currentText(),palette.gold,{12,y},16,true);
        y += 32;
        QSizeF planSize(900,550);
        if (!m_floorImage.isNull()) {
            planSize = m_floorImage.size();
            planSize.scale(900,650,Qt::KeepAspectRatio);
        }
        m_floorRect = QRectF(QPointF(12,y),planSize);
        auto *outline = m_scene->addRect(m_floorRect,QPen(palette.border),QBrush(palette.surface));
        outline->setZValue(-3);
        if (!m_floorImage.isNull()) {
            auto *image = m_scene->addPixmap(m_floorImage);
            image->setTransformationMode(Qt::SmoothTransformation);
            image->setScale(planSize.width()/m_floorImage.width());
            image->setPos(m_floorRect.topLeft());
            image->setZValue(-2);
        } else {
            QPen grid(palette.border);
            grid.setCosmetic(true);
            for (qreal x=m_floorRect.left()+30; x<m_floorRect.right(); x+=30)
                m_scene->addLine(x,m_floorRect.top(),x,m_floorRect.bottom(),grid)->setZValue(-2);
            for (qreal yy=m_floorRect.top()+30; yy<m_floorRect.bottom(); yy+=30)
                m_scene->addLine(m_floorRect.left(),yy,m_floorRect.right(),yy,grid)->setZValue(-2);
        }
        // Show only the selected unresolved device's range loci, clipped to
        // the plan. An ellipse is a distance constraint, never a guessed pin.
        const auto selectedDevice=m_devices.value(QHostAddress(m_selected).toIPv4Address());
        const auto selectedMac=NetworkSecurityModel::identity(selectedDevice);
        if (!m_physical.location(selectedDevice) && !m_autoLocations.contains(selectedMac)
            && !m_security.value(selectedDevice.address.toIPv4Address()).multipleAddresses) {
            auto *clip=m_scene->addRect(m_floorRect,Qt::NoPen,Qt::NoBrush);
            clip->setFlag(QGraphicsItem::ItemClipsChildrenToShape);
            clip->setZValue(-1);
            QPen pen(palette.warning,1.5,Qt::DashLine);
            pen.setCosmetic(true);
            for (const auto &hint:m_rangeHints.value(selectedMac)) {
                if (hint.floorId!=floor) continue;
                const QPointF center(m_floorRect.left()+hint.anchor.x()*m_floorRect.width(),
                    m_floorRect.top()+hint.anchor.y()*m_floorRect.height());
                const qreal rx=hint.normalizedRadius.x()*m_floorRect.width(),ry=hint.normalizedRadius.y()*m_floorRect.height();
                auto *ring=new QGraphicsEllipseItem(QRectF(center.x()-rx,center.y()-ry,2*rx,2*ry),clip);
                ring->setPen(pen);
                ring->setToolTip(trMap("Mesafe: %1 m · Kesin konum değil").arg(hint.meters,0,'f',1));
                auto *anchor=new QGraphicsEllipseItem(QRectF(center.x()-4,center.y()-4,8,8),clip);
                anchor->setBrush(palette.warning);
                anchor->setPen(Qt::NoPen);
            }
        }
        y = m_floorRect.bottom()+28;
    } else {
        sceneText(m_scene, historical ? trMap("Geçmiş fiziksel konum kaydedilmedi.")
            : !m_physicalWritable ? trMap("Kat planı okunamadı. Kayıtlar korunuyor.")
            : trMap("Başlamak için kat ekleyin."),palette.muted,{12,y},15);
        y += 36;
    }
    sceneText(m_scene,trMap("Konumsuz ve diğer kattaki cihazlar"),palette.text,{12,y},15,true);
    y += 32;
    int trayIndex = 0;
    for (const auto &group : groups) {
        if (!groupFilter.isEmpty() && group.cidr() != groupFilter) continue;
        for (const auto &device : group.devices) {
            const auto ip = device.address.toString();
            const auto assessment = m_security.value(device.address.toIPv4Address());
            auto location = historical ? std::nullopt : m_physical.location(device);
            const auto mac = NetworkSecurityModel::identity(device);
            const auto estimate = m_autoLocations.constFind(mac);
            const bool automatic = !historical && !location && !assessment.multipleAddresses
                && estimate != m_autoLocations.cend() && m_physical.hasFloor(estimate->floorId);
            if (automatic) location = PhysicalPlacement{estimate->floorId,estimate->position,{}};
            const bool placed = hasFloor && location && location->floorId == floor && !assessment.multipleAddresses;
            const QString status = placed ? (automatic ? trMap("Otomatik tahmin")
                : location->room.isEmpty() ? trMap("Elle yerleştirildi") : location->room)
                : location && !assessment.multipleAddresses ? trMap("Diğer kat")
                : !historical && !localLinkText(ip).isEmpty() ? localLinkText(ip)
                : !historical && !locationSignalText(mac).isEmpty() ? locationSignalText(mac)
                : trMap("Konum bilinmiyor");
            auto *node = new DeviceNode(device,!historical && m_localAddresses.contains(ip),palette,
                MapPerformanceLayer::Off,{},status,placed ? (automatic ? palette.warning : palette.gold) : palette.muted,assessment,false);
            m_scene->addItem(node);
            if (placed) {
                constexpr qreal scale = 0.65;
                node->setScale(scale);
                node->setPos(m_floorRect.left()+location->position.x()*m_floorRect.width()-NodeWidth*scale/2,
                    m_floorRect.top()+location->position.y()*m_floorRect.height()-NodeHeight*scale/2);
            } else {
                node->setPos(12+(trayIndex%4)*(NodeWidth+Gap),y+(trayIndex/4)*(NodeHeight+Gap));
                ++trayIndex;
            }
            const bool movable = hasFloor && m_physicalWritable && !historical
                && !NetworkSecurityModel::identity(device).isEmpty() && !assessment.multipleAddresses;
            node->setFlag(QGraphicsItem::ItemIsMovable,movable);
            if (movable) {
                node->setCursor(Qt::OpenHandCursor);
                node->positionDropped = [this,ip](QPointF point) { dropPhysicalDevice(ip,point); };
            }
            node->setData(6,placed);
            node->setData(7,placed && automatic);
            if (!historical && !locationSignalText(mac).isEmpty())
                node->setToolTip(node->toolTip() + QStringLiteral(" · ") + locationSignalText(mac).toHtmlEscaped()
                    + QStringLiteral(" · ") + trMap("Sinyal bilgisi fiziksel konum değildir."));
            if (automatic) node->setToolTip(node->toolTip() + QStringLiteral(" · ") + trMap("Otomatik tahmin")
                + QStringLiteral(" · ") + trMap("%1 referans · Ölçüm uyumsuzluğu %2 m")
                    .arg(estimate->anchors).arg(estimate->residualMeters,0,'f',2));
            m_visibleOrder.append(ip);
            ++m_visibleCount;
            if (ip == m_selected) selection = node;
        }
    }
    if (selection) selection->setSelected(true);
    else m_selected.clear();
    m_rebuilding = false;
    const qreal bottom = y+qMax(1,(trayIndex+3)/4)*(NodeHeight+Gap);
    // Clipped range contours may have huge raw bounding rectangles; fit the actual plan and tray.
    m_scene->setSceneRect(QRectF(-80,-20,width+184,bottom+100));
    m_count->setText(trMap("%1 / %2 cihaz").arg(m_visibleCount).arg(total));
    m_scopeLabel->setText(historical ? trMap("Geçmiş") : trMap("Fiziksel konum"));
    m_empty->hide();
    if (m_needsFit && isVisible()) {
        fitMap();
        // A large unplaced inventory should not shrink the floor plan into
        // unreadable thumbnails. Users can still explicitly fit all items.
        if (hasFloor && m_view->transform().m11() < 0.45) {
            m_view->resetTransform();
            static_cast<MapView *>(m_view)->zoomBy(0.65);
            m_view->centerOn(m_floorRect.center());
        }
        m_needsFit = false;
    } else m_view->centerOn(previousCenter);
    if (m_focusSelection && selection) m_view->ensureVisible(selection,30,30);
    m_focusSelection = false;
    updateZoomLabel();
    updateDetails();
}

void NetworkMapPage::refreshAutomaticLocation()
{
    if (!isVisible() || !measurementMode() || isReplay()) return;
    if (topologyMode()) refreshTopologyNeighbors();
    // Providers publish calibrated measurements atomically; no endpoint or
    // remote login is guessed. Expired data disappears at the next refresh.
    QMap<QString,PhysicalEstimate> estimates;
    QMap<QString,PhysicalSignal> evidence;
    QMap<QString,QVector<PhysicalRangeHint>> hints;
    QFile feed(QDir(physicalDirectory()).filePath(QStringLiteral("ranging.json")));
    m_feedStatus=trMap("Referans ölçüm dosyası yok");
    if (feed.exists()) m_feedStatus=trMap("Referans ölçüm dosyası okunamadı");
    if (feed.open(QIODevice::ReadOnly) && feed.size() <= 2*1024*1024) {
        QJsonParseError error;
        const auto document=QJsonDocument::fromJson(feed.readAll(),&error);
        if (error.error==QJsonParseError::NoError && document.isObject()) {
            const auto now=QDateTime::currentDateTimeUtc();
            estimates=PhysicalLocation::estimates(document.object(),m_physical,now);
            evidence=PhysicalLocation::signalEvidence(document.object(),m_physical,now);
            hints=PhysicalLocation::rangeHints(document.object(),m_physical,now);
            m_feedStatus=estimates.isEmpty() && evidence.isEmpty() && hints.isEmpty()
                ? trMap("Referans verisi geçersiz, eski veya yetersiz")
                : trMap("Referans: %1 konum · %2 sinyal · %3 mesafe kaydı").arg(estimates.size()).arg(evidence.size()).arg(hints.size());
        }
    }
    m_autoLocations=estimates;
    m_anchorSignals=evidence;
    m_rangeHints=hints;
    readRouterLocation();
    updatePerformanceLegend();
    scheduleUpdate();
#ifdef Q_OS_LINUX
    if (m_wirelessProcess) return;
    m_pendingSignals.clear();
    m_pendingLocalLinks.clear();
    m_wirelessSucceeded=0;
    m_wirelessFailed=0;
    m_readingLink=false;
    m_wirelessInterfaces.clear();
    for (const auto &iface:QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsUp)) continue;
        const QString name=iface.name();
        if (name.contains('/') || name.isEmpty()) continue;
        const QDir sys(QStringLiteral("/sys/class/net/")+name);
        if (sys.exists(QStringLiteral("wireless")) || sys.exists(QStringLiteral("phy80211")))
            m_wirelessInterfaces.append(name);
        if (m_wirelessInterfaces.size()>=8) break;
    }
    if (m_wirelessInterfaces.isEmpty()) m_wirelessStatus=trMap("Etkin Wi-Fi arayüzü yok");
    else m_wirelessStatus=trMap("Wi-Fi ölçümü sürüyor");
    nextWirelessInterface();
#else
    m_wirelessStatus=trMap("Yerel Wi-Fi ölçümü yalnızca Linux'ta destekleniyor");
#endif
}

void NetworkMapPage::nextWirelessInterface()
{
#ifdef Q_OS_LINUX
    const QString iw=QStandardPaths::findExecutable(QStringLiteral("iw"));
    if ((m_wirelessInterfaces.isEmpty() && !m_readingLink) || iw.isEmpty() || !isVisible() || !measurementMode() || isReplay()) {
        m_stationSignals=m_pendingSignals;
        m_localLinks=m_pendingLocalLinks;
        if (iw.isEmpty()) m_wirelessStatus=trMap("iw bulunamadı");
        else if (m_wirelessSucceeded+m_wirelessFailed>0)
            m_wirelessStatus=trMap("Wi-Fi sorguları: %1 başarılı · %2 başarısız").arg(m_wirelessSucceeded).arg(m_wirelessFailed);
        m_wirelessInterfaces.clear();
        m_readingLink=false;
        if (isVisible() && measurementMode() && !isReplay()) { updatePerformanceLegend(); scheduleUpdate(); }
        return;
    }
    auto *process=new QProcess(this);
    m_wirelessProcess=process;
    auto environment=QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"),QStringLiteral("C"));
    process->setProcessEnvironment(environment);
    connect(process,&QProcess::finished,this,[this,process](int exitCode,QProcess::ExitStatus status){
        finishWirelessRead(process,status==QProcess::NormalExit && exitCode==0);
    });
    connect(process,&QProcess::errorOccurred,this,[this,process](QProcess::ProcessError error){
        if (error==QProcess::FailedToStart) finishWirelessRead(process,false);
    });
    if (!m_readingLink) {
        m_wirelessInterface=m_wirelessInterfaces.takeFirst();
        process->start(iw,{QStringLiteral("dev"),m_wirelessInterface,QStringLiteral("station"),QStringLiteral("dump")});
    } else {
        process->start(iw,{QStringLiteral("dev"),m_wirelessInterface,QStringLiteral("link")});
    }
    QTimer::singleShot(1800,process,[process]{ if (process->state()!=QProcess::NotRunning) process->kill(); });
#endif
}

void NetworkMapPage::finishWirelessRead(QProcess *process,bool success)
{
    if (process!=m_wirelessProcess) return;
    const auto output=process->readAllStandardOutput();
    if (success && output.size()<=256*1024) {
        ++m_wirelessSucceeded;
        if (m_readingLink) {
            const auto link=PhysicalLocation::connectedLink(output);
            if (link) {
                const auto iface=QNetworkInterface::interfaceFromName(m_wirelessInterface);
                for (const auto &entry:iface.addressEntries()) {
                    const auto ip=entry.ip();
                    if (ip.protocol()==QAbstractSocket::IPv4Protocol)
                        m_pendingLocalLinks.insert(ip.toString(),*link);
                }
            }
        } else {
            const auto readings=PhysicalLocation::stationSignals(output);
            for (auto it=readings.cbegin();it!=readings.cend();++it)
                m_pendingSignals[it.key()]=qMax(m_pendingSignals.value(it.key(),-127),it.value());
        }
    } else ++m_wirelessFailed;
    m_readingLink=!m_readingLink;
    m_wirelessProcess=nullptr;
    process->deleteLater();
    nextWirelessInterface();
}

QString NetworkMapPage::locationSignalText(const QString &mac) const
{
    if (m_anchorSignals.contains(mac)) {
        const auto e=m_anchorSignals.value(mac);
        return QStringLiteral("%1 · %2 dBm").arg(e.anchor).arg(e.dbm);
    }
    if (m_routerAssociations.contains(mac)) {
        const auto record=m_routerAssociations.value(mac);
        QString result=trMap("AP: %1").arg(record.accessPoint);
        if (record.dbm) result+=QStringLiteral(" · %1 dBm").arg(*record.dbm);
        return result;
    }
    if (m_stationSignals.contains(mac))
        return trMap("Yerel Wi-Fi eş sinyali: %1 dBm").arg(m_stationSignals.value(mac));
    return {};
}

void NetworkMapPage::configureRouterLocation()
{
    if (!measurementMode() || isReplay() || !m_physicalWritable) return;
    bool ok=false;
    const QString target=QInputDialog::getText(this,trMap("Router ölçüm kaynağı"),
        trMap("Yetkili OpenWrt/Linux SSH adresi (kullanıcı@sunucu). Anahtar ve bilinen sunucu gerekli. Kapatmak için boş bırakın."),
        QLineEdit::Normal,m_routerTarget,&ok).trimmed();
    if (!ok) return;
    static const QRegularExpression valid(QStringLiteral("^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,31}@[a-zA-Z0-9][a-zA-Z0-9.-]{0,252}$"));
    if (!target.isEmpty() && !valid.match(target).hasMatch()) {
        QMessageBox::warning(this,trMap("Router ölçüm kaynağı"),trMap("Geçersiz SSH adresi."));
        return;
    }
    QSaveFile file(QDir(physicalDirectory()).filePath(QStringLiteral("router.json")));
    const auto bytes=QJsonDocument(QJsonObject{{"target",target}}).toJson(QJsonDocument::Compact);
    if (!QDir().mkpath(physicalDirectory()) || !file.open(QIODevice::WriteOnly)
        || file.write(bytes)!=bytes.size() || !file.commit()) {
        QMessageBox::warning(this,trMap("Router ölçüm kaynağı"),trMap("Kat planı kaydedilemedi."));
        return;
    }
    ++m_routerGeneration;
    m_routerTarget=target;
    m_routerAssociations.clear();
    m_routerStatus.clear();
    if (m_routerProcess) {
        auto *old=m_routerProcess;
        m_routerProcess=nullptr;
        disconnect(old,nullptr,this,nullptr);
        old->kill();
        old->deleteLater();
    }
    refreshAutomaticLocation();
}

void NetworkMapPage::readRouterLocation()
{
    if (m_routerTarget.isEmpty() || m_routerProcess) return;
    const auto ssh=QStandardPaths::findExecutable(QStringLiteral("ssh"));
    if (ssh.isEmpty()) {
        m_routerAssociations.clear();
        m_routerStatus=trMap("SSH istemcisi bulunamadı");
        return;
    }
    auto *process=new QProcess(this);
    m_routerProcess=process;
    const auto generation=m_routerGeneration;
    connect(process,&QProcess::finished,this,[this,process,generation](int code,QProcess::ExitStatus status){
        if (generation==m_routerGeneration) finishRouterLocation(process,code==0 && status==QProcess::NormalExit);
    });
    connect(process,&QProcess::errorOccurred,this,[this,process,generation](QProcess::ProcessError error){
        if (generation==m_routerGeneration && error==QProcess::FailedToStart) finishRouterLocation(process,false);
    });
    // Fixed read-only command; target is validated, no user-controlled shell fragments,
    // no password prompt, unknown host keys are never accepted automatically.
    const QString command=QStringLiteral("export LC_ALL=C; found=0; "
        "if command -v ubus >/dev/null; then "
        "for ap in $(ubus list 'hostapd.*'); do "
        "data=$(ubus call \"$ap\" get_clients 2>/dev/null) || continue; "
        "printf 'LEORADAR_UBUS %s\\n%s\\n' \"${ap#hostapd.}\" \"$data\"; found=1; done; fi; "
        "if command -v iw >/dev/null; then "
        "for i in $(iw dev | awk '/Interface / {i=$2} /type AP$/ {print i}'); do "
        "data=$(iw dev \"$i\" station dump 2>/dev/null) || continue; "
        "printf 'LEORADAR_IW %s\\n%s\\n' \"$i\" \"$data\"; found=1; done; fi; "
        "if command -v ubus >/dev/null && command -v jsonfilter >/dev/null; then "
        "for i in $(ubus call iwinfo devices 2>/dev/null | jsonfilter -e '@.devices[*]'); do "
        "case \"$i\" in *[!a-zA-Z0-9_.-]*|'') continue;; esac; "
        "args=$(printf '{\"device\":\"%s\"}' \"$i\"); "
        "mode=$(ubus call iwinfo info \"$args\" 2>/dev/null | jsonfilter -e '@.mode'); "
        "case \"$mode\" in Master|AP) ;; *) continue;; esac; "
        "data=$(ubus call iwinfo assoclist \"$args\" 2>/dev/null) || continue; "
        "printf 'LEORADAR_IWINFO %s\\n%s\\n' \"$i\" \"$data\"; found=1; done; fi; "
        "[ \"$found\" = 1 ]");
    process->start(ssh,{QStringLiteral("-oBatchMode=yes"),QStringLiteral("-oStrictHostKeyChecking=yes"),
        QStringLiteral("-oConnectTimeout=3"),QStringLiteral("-oNumberOfPasswordPrompts=0"),
        QStringLiteral("-oClearAllForwardings=yes"),QStringLiteral("-T"),
        m_routerTarget,command});
    QTimer::singleShot(4000,process,[process]{ if (process->state()!=QProcess::NotRunning) process->kill(); });
}

void NetworkMapPage::finishRouterLocation(QProcess *process,bool success)
{
    if (process!=m_routerProcess) return;
    m_routerProcess=nullptr;
    const auto output=process->readAllStandardOutput();
    m_routerAssociations=success && output.size()<=512*1024
        ? PhysicalLocation::routerAssociations(output) : QMap<QString,WirelessAssociation>{};
    m_routerStatus=success && output.size()<=512*1024
        ? trMap("Router ölçümü: %1").arg(m_routerAssociations.size())
        : trMap("Router ölçümü başarısız · SSH ve iw kontrol edin");
    if (!success) {
        const auto error=QString::fromUtf8(process->readAllStandardError());
        if (error.contains(QStringLiteral("Permission denied"),Qt::CaseInsensitive))
            m_routerStatus=trMap("Router: SSH kimlik doğrulaması başarısız");
        else if (error.contains(QStringLiteral("Host key verification failed"),Qt::CaseInsensitive))
            m_routerStatus=trMap("Router: SSH sunucu anahtarı doğrulanamadı");
        else if (error.contains(QStringLiteral("Connection refused"),Qt::CaseInsensitive))
            m_routerStatus=trMap("Router: SSH bağlantısı reddedildi");
    }
    process->deleteLater();
    if (isVisible() && measurementMode() && !isReplay()) { updatePerformanceLegend(); scheduleUpdate(); }
}

QString NetworkMapPage::localLinkText(const QString &ip) const
{
    if (!m_localAddresses.contains(ip) || !m_localLinks.contains(ip)) return {};
    const auto link=m_localLinks.value(ip);
    QString result=trMap("Bağlı AP: %1").arg(link.accessPoint);
    if (link.dbm) result+=QStringLiteral(" · %1 dBm").arg(*link.dbm);
    if (link.frequencyMHz) result+=QStringLiteral(" · %1 MHz").arg(link.frequencyMHz);
    return result;
}

void NetworkMapPage::showLocationDiagnostics()
{
    if (!measurementMode() || isReplay()) return;
    int total=0,macs=0,matching=0,manual=0,coordinates=0;
    for (const auto &d:m_devices) {
        if (!d.address.isInSubnet(m_scope,m_prefix)) continue;
        ++total;
        const auto mac=NetworkSecurityModel::identity(d);
        if (!mac.isEmpty()) ++macs;
        if (!locationSignalText(mac).isEmpty() || !localLinkText(d.address.toString()).isEmpty()) ++matching;
        if (m_physical.location(d)) ++manual;
        else if (m_autoLocations.contains(mac) && !m_security.value(d.address.toIPv4Address()).multipleAddresses) ++coordinates;
    }
    QMessageBox dialog(this);
    dialog.setWindowTitle(trMap("Ölçüm durumu"));
    dialog.setTextFormat(Qt::PlainText);
    dialog.setText(trMap("Cihaz: %1 · MAC: %2 · Eşleşen ölçüm: %3").arg(total).arg(macs).arg(matching)
        + QStringLiteral("\n") + trMap("Elle yerleştirilen: %1 · Otomatik koordinat: %2").arg(manual).arg(coordinates)
        + QStringLiteral("\n\n") + m_wirelessStatus
        + QStringLiteral("\n") + (m_routerTarget.isEmpty()?trMap("Router ölçümü yapılandırılmadı"):m_routerStatus)
        + QStringLiteral("\n") + m_feedStatus
        + QStringLiteral("\n\n") + trMap("AP bağlantısı oda veya koordinat kanıtı değildir. Üç bağımsız kalibre edilmiş mesafe gerekir."));
    dialog.exec();
}

void NetworkMapPage::rebuildTopology(const QVector<NetworkMapGroup> &all,
    const QVector<NetworkMapGroup> &filtered,const QString &groupFilter,const QHostAddress &scope,int prefix)
{
    const auto palette=colors();
    const bool historical=isReplay();
    const auto previousCenter=m_view->mapToScene(m_view->viewport()->rect().center());
    QVector<Device> inventory;
    QSet<QString> visible;
    for (const auto &group:all) inventory+=group.devices;
    for (const auto &group:filtered) {
        if (!groupFilter.isEmpty() && group.cidr()!=groupFilter) continue;
        for (const auto &d:group.devices) visible.insert(d.address.toString());
    }
    QVector<TopologyRoute> routes;
#ifdef Q_OS_LINUX
    if (!historical) {
        QFile file(QStringLiteral("/proc/net/route"));
        if (file.open(QIODevice::ReadOnly)) routes=NetworkTopology::linuxDefaultRoutes(file.read(1024*1024));
    }
#endif
    QJsonObject external;
    if (!historical) {
        QFile file(QDir(physicalDirectory()).filePath(QStringLiteral("topology.json")));
        if (file.open(QIODevice::ReadOnly) && file.size()<=2*1024*1024) {
            const auto document=QJsonDocument::fromJson(file.readAll());
            if (document.isObject()) external=document.object();
        }
    }
    const auto iface=QNetworkInterface::interfaceFromIndex(m_interfaceIndex);
    QSet<QString> scopedLocal;
    if (!historical)
        for (const auto &entry:iface.addressEntries())
            if (m_localAddresses.contains(entry.ip().toString())) scopedLocal.insert(entry.ip().toString());
    m_topology=NetworkTopology::build(inventory,scope,prefix,iface.name(),scopedLocal,routes,
        m_localLinks,m_routerAssociations,m_routerTarget,external,QDateTime::currentDateTimeUtc(),historical,
        m_topologyMeasured.isValid() && m_topologyMeasured.secsTo(QDateTime::currentDateTimeUtc())<=15
            ? m_topologyNeighbors : QVector<TopologyNeighbor>{});
    m_rebuilding=true;
    m_scene->clear();
    m_scene->setBackgroundBrush(palette.canvas);
    m_visibleOrder.clear();
    m_visibleCount=0;
    QGraphicsItem *selection=nullptr;
    QMap<QString,QPointF> positions;
    const int columns=columnsForWidth(m_view->width());
    const qreal width=columns*NodeWidth+(columns-1)*Gap+32;
    qreal y=12;
    const auto heading=[&](const QString &title) {
        sceneText(m_scene,title,palette.gold,{16,y},15,true);
        y+=30;
    };
    const auto infrastructureTitle=[&](const QString &id) {
        if (id.startsWith(QStringLiteral("gateway:"))) return trMap("Varsayılan ağ geçidi");
        if (id.startsWith(QStringLiteral("subnet:"))) return trMap("Mantıksal ağ");
        if (id.startsWith(QStringLiteral("neighbor:"))) return trMap("LLDP/CDP");
        return trMap("Erişim noktası");
    };
    const auto drawInfrastructure=[&](const QString &id,const QPointF &p) {
        auto *box=m_scene->addRect(QRectF(p,QSizeF(NodeWidth,NodeHeight)),QPen(palette.border),QBrush(palette.raised));
        box->setData(8,id);
        box->setToolTip(infrastructureTitle(id)+QStringLiteral(" · ")+m_topology.infrastructure.value(id).toHtmlEscaped());
        sceneText(m_scene,infrastructureTitle(id),palette.gold,p+QPointF(10,8),13,true);
        auto *label=sceneText(m_scene,QFontMetrics(QApplication::font()).elidedText(m_topology.infrastructure.value(id),
            Qt::ElideRight,int(NodeWidth-20)),palette.text,p+QPointF(10,34),13);
        label->setToolTip(box->toolTip());
        positions.insert(id,p+QPointF(NodeWidth/2,NodeHeight/2));
    };
    QSet<QString> infrastructureDevices,observed;
    for (const auto &link:m_topology.links) {
        if (link.evidence==TopologyEvidence::Route || link.evidence==TopologyEvidence::WifiAssociation
            || link.evidence==TopologyEvidence::Lldp || link.evidence==TopologyEvidence::Cdp || link.evidence==TopologyEvidence::SwitchFdb)
            infrastructureDevices.insert(link.to);
        if (link.evidence!=TopologyEvidence::Logical && link.evidence!=TopologyEvidence::Stale) {
            observed.insert(link.from);observed.insert(link.to);
        }
    }
    const auto drawDevice=[&](const QString &id,const QPointF &p) {
        const auto d=m_topology.devices.value(id);
        auto assessment=m_security.value(d.address.toIPv4Address());
        QString status=trMap("Bağlantı bilinmiyor");
        QColor color=palette.muted;
        for (const auto &link:m_topology.links) {
            if (link.from!=id && link.to!=id) continue;
            if (link.evidence==TopologyEvidence::Route && link.to==id) {
                assessment.kind=MapDeviceKind::Router;status=trMap("Varsayılan ağ geçidi");color=palette.online;break;
            }
            if (link.evidence==TopologyEvidence::WifiAssociation && link.to==id) {
                assessment.kind=MapDeviceKind::AccessPoint;status=trMap("Erişim noktası");color=palette.online;break;
            }
            if (link.evidence!=TopologyEvidence::Logical && link.evidence!=TopologyEvidence::Stale) {
                status=topologyEvidenceText(link.evidence);
                color=link.evidence==TopologyEvidence::SwitchFdb?palette.warning:palette.online;
            }
        }
        auto *node=new DeviceNode(d,!historical&&m_localAddresses.contains(id),palette,MapPerformanceLayer::Off,
            {},status,color,assessment,false);
        node->setPos(p);m_scene->addItem(node);
        positions.insert(id,p+QPointF(NodeWidth/2,NodeHeight/2));
        m_visibleOrder.append(id);++m_visibleCount;
        if (id==m_selected) selection=node;
    };
    const auto layoutSection=[&](const QString &title,const QStringList &ids,bool synthetic) {
        if (ids.isEmpty()) return;
        heading(title);
        for (int i=0;i<ids.size();++i) {
            const QPointF p(16+(i%columns)*(NodeWidth+Gap),y+(i/columns)*(NodeHeight+Gap));
            if (synthetic) drawInfrastructure(ids.at(i),p); else drawDevice(ids.at(i),p);
        }
        y+=((ids.size()+columns-1)/columns)*(NodeHeight+Gap)+18;
    };
    layoutSection(trMap("Ağ altyapısı"),m_topology.infrastructure.keys(),true);
    QStringList infra,known,unknown;
    for (auto it=m_topology.devices.cbegin();it!=m_topology.devices.cend();++it) {
        if (!visible.contains(it.key())) continue;
        if (infrastructureDevices.contains(it.key())) infra.append(it.key());
        else if (observed.contains(it.key())) known.append(it.key());
        else unknown.append(it.key());
    }
    layoutSection(trMap("Tespit edilen altyapı cihazları"),infra,false);
    layoutSection(trMap("İlişkisi gözlemlenen cihazlar"),known,false);
    layoutSection(trMap("Yalnızca ağ üyeliği bilinen cihazlar"),unknown,false);
    // Large graphs remain readable: select a device to isolate its edges.
    const bool isolate=m_topology.links.size()>48;
    for (const auto &link:m_topology.links) {
        if (!positions.contains(link.from)||!positions.contains(link.to)) continue;
        if (isolate && link.from!=m_selected && link.to!=m_selected) continue;
        QColor color=link.evidence==TopologyEvidence::Stale||link.evidence==TopologyEvidence::Logical
            ? palette.muted : link.evidence==TopologyEvidence::SwitchFdb ? palette.warning : palette.online;
        const auto style=link.evidence==TopologyEvidence::Stale?Qt::DotLine:
            link.evidence==TopologyEvidence::Logical||link.evidence==TopologyEvidence::SwitchFdb?Qt::DashLine:Qt::SolidLine;
        QPen pen(color,link.from==m_selected||link.to==m_selected?2.4:1.25,style);
        pen.setCosmetic(true);
        const auto a=positions.value(link.from),b=positions.value(link.to);
        QPainterPath path(a);
        const qreal mid=(a.y()+b.y())/2;
        path.lineTo(a.x(),mid);path.lineTo(b.x(),mid);path.lineTo(b);
        auto *edge=m_scene->addPath(path,pen);
        edge->setZValue(-2);edge->setData(9,int(link.evidence));
        edge->setToolTip(topologyEvidenceText(link.evidence)+QStringLiteral(" · ")+link.detail.toHtmlEscaped());
    }
    if (isolate) sceneText(m_scene,trMap("Büyük ağ · Bağlantıları görmek için cihaz seçin."),palette.muted,{16,y},13);
    if (selection) selection->setSelected(true); else m_selected.clear();
    m_rebuilding=false;
    m_scene->setSceneRect(QRectF(-12,0,width+24,qMax<qreal>(y+36,200)));
    m_count->setText(trMap("%1 / %2 cihaz").arg(m_visibleCount).arg(inventory.size()));
    m_scopeLabel->setText(trMap("Akıllı ağ topolojisi")+QStringLiteral(" · ")+scope.toString()+QLatin1Char('/')+QString::number(prefix));
    m_empty->setVisible(m_visibleCount==0);
    m_empty->setText(trMap("Eşleşen cihaz bulunamadı"));
    if (m_needsFit && isVisible()) {
        fitMap();
        if (m_view->transform().m11()<0.4) {
            m_view->resetTransform();static_cast<MapView *>(m_view)->zoomBy(0.6);m_view->centerOn(QPointF(width/2,200));
        }
        m_needsFit=false;
    } else m_view->centerOn(previousCenter);
    if (m_focusSelection && selection) m_view->ensureVisible(selection,30,30);
    m_focusSelection=false;
    updateZoomLabel();updateDetails();
}

void NetworkMapPage::refreshTopologyNeighbors()
{
    if (m_topologyProcess || !topologyMode() || isReplay()) return;
    const auto executable=QStandardPaths::findExecutable(QStringLiteral("lldpcli"));
    if (executable.isEmpty()) { m_topologyNeighbors.clear();m_topologyMeasured=QDateTime();return; }
    auto *process=new QProcess(this);
    m_topologyProcess=process;
    const auto finish=[this,process](bool success) {
        if (process!=m_topologyProcess) return;
        const auto output=process->readAllStandardOutput();
        m_topologyNeighbors=success ? NetworkTopology::localNeighbors(output) : QVector<TopologyNeighbor>{};
        m_topologyMeasured=QDateTime::currentDateTimeUtc();
        m_topologyProcess=nullptr;
        process->deleteLater();
        if (isVisible() && topologyMode() && !isReplay()) scheduleUpdate();
    };
    connect(process,&QProcess::finished,this,[finish](int code,QProcess::ExitStatus status){finish(code==0 && status==QProcess::NormalExit);});
    connect(process,&QProcess::errorOccurred,this,[finish](QProcess::ProcessError error){if (error==QProcess::FailedToStart) finish(false);});
    process->start(executable,{QStringLiteral("-f"),QStringLiteral("keyvalue"),QStringLiteral("show"),QStringLiteral("neighbors")});
    QTimer::singleShot(2000,process,[process]{if (process->state()!=QProcess::NotRunning) process->kill();});
}
