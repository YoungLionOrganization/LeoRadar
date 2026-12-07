#include "workspace_page.h"
#include "../widgets/live_topology_view.h"
#include "../widgets/live_device_list_view.h"
#include "../widgets/younglion_icons.h"
#include "../widgets/motion.h"

#include <QCheckBox>
#include <QComboBox>
#include <QStackedWidget>
#include <QSignalBlocker>
#include <QCoreApplication>
#include <QFrame>
#include <QResizeEvent>
#include <QEvent>
#include <QStyle>
#include <QSizePolicy>
#include <QScrollArea>
#include <QTimer>
#include <QFontMetrics>
#include <QLocale>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QSettings>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSlider>
#include <algorithm>
#include <QStringList>

namespace {
QString trWorkspace(const char *text)
{
    return QCoreApplication::translate("LeoRadar", text);
}

QLabel *makeCaption(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName("MetricHint");
    return label;
}

QLabel *makeValue(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName("ContextValue");
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(false);
    return label;
}
}

WorkspacePage::WorkspacePage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("LiveMonitoringPage");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    // Separate session configuration from the changing status so translations never steal graph width.
    auto *sessionBar = new QFrame(this);
    sessionBar->setObjectName("LiveMonitoringToolbar");
    auto *sessionLayout = new QVBoxLayout(sessionBar);
    sessionLayout->setContentsMargins(12, 9, 12, 9);
    sessionLayout->setSpacing(7);
    m_sessionActionsLayout = new QBoxLayout(QBoxLayout::TopToBottom);
    m_sessionActionsLayout->setSpacing(7);
    auto *targetLayout = new QHBoxLayout;
    targetLayout->setSpacing(8);
    auto *optionLayout = new QHBoxLayout;
    optionLayout->setSpacing(8);
    m_sessionActionsLayout->addLayout(targetLayout, 1);
    m_sessionActionsLayout->addLayout(optionLayout);
    sessionLayout->addLayout(m_sessionActionsLayout);

    auto *adapterLabel = makeCaption(trWorkspace("AĞ"), sessionBar);
    adapterLabel->setObjectName("WorkspaceAdapterLabel");
    m_interfaceSelector = new QComboBox(sessionBar);
    m_interfaceSelector->setObjectName("WorkspaceInterfaceSelector");
    m_interfaceSelector->setMinimumWidth(125);
    m_interfaceSelector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_interfaceSelector->setMinimumContentsLength(12);
    m_interfaceSelector->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_interfaceSelector->setToolTip(trWorkspace("Canlı izleme için kullanılacak ağ arayüzü"));
    adapterLabel->setBuddy(m_interfaceSelector);
    targetLayout->addWidget(adapterLabel);
    targetLayout->addWidget(m_interfaceSelector, 1);

    m_toggleButton = new QPushButton(trWorkspace("Canlı izlemeyi başlat"), sessionBar);
    m_toggleButton->setObjectName("Primary");
    m_toggleButton->setIconSize(QSize(20, 20));
    m_toggleButton->setMinimumWidth(130);
    m_toggleButton->setMinimumHeight(34);
    targetLayout->addWidget(m_toggleButton);

    auto *intervalLabel = makeCaption(trWorkspace("ARALIK"), sessionBar);
    intervalLabel->setObjectName("WorkspaceIntervalLabel");
    m_interval = new QSpinBox(sessionBar);
    m_interval->setObjectName("WorkspaceInterval");
    m_interval->setRange(1, 300);
    m_interval->setValue(5);
    m_interval->setSuffix(trWorkspace(" s"));
    m_interval->setMinimumWidth(88);
    m_interval->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    intervalLabel->setBuddy(m_interval);
    optionLayout->addWidget(intervalLabel);
    optionLayout->addWidget(m_interval);

    m_recordHistory = new QCheckBox(trWorkspace("Geçmiş"), sessionBar);
    m_recordHistory->setObjectName("WorkspaceRecordHistory");
    m_recordHistory->setChecked(true);
    m_recordHistory->setToolTip(
        trWorkspace("Etkin olduğunda tamamlanan her tur tarama geçmişine eklenir."));
    optionLayout->addWidget(m_recordHistory);
    optionLayout->addStretch(1);

    auto *statusRow = new QHBoxLayout;
    statusRow->setSpacing(10);
    m_status = makeValue(trWorkspace("İzleme kapalı"), sessionBar);
    m_status->setObjectName("WorkspaceStatus");
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    statusRow->addWidget(m_status, 2);

    m_scope = makeCaption(QString(), sessionBar);
    m_scope->setObjectName("WorkspaceScope");
    m_scope->setTextFormat(Qt::PlainText);
    m_scope->hide(); // The interface selector already shows the scope; full scope remains in the status tooltip.
    m_completedCycles = makeCaption(trWorkspace("%1 tur").arg(0), sessionBar);
    m_completedCycles->setObjectName("WorkspaceCompletedCycles");
    statusRow->addWidget(m_completedCycles);
    m_lastCompleted = makeCaption(QStringLiteral("—"), sessionBar);
    m_lastCompleted->setObjectName("WorkspaceLastCompleted");
    m_lastCompleted->setWordWrap(true);
    statusRow->addWidget(m_lastCompleted, 1);
    sessionLayout->addLayout(statusRow);
    m_progressStrip = new Motion::ProgressStrip(sessionBar);
    m_progressStrip->setAccessibleName(trWorkspace("Canlı tarama ilerlemesi"));
    sessionLayout->addWidget(m_progressStrip);
    layout->addWidget(sessionBar);

    // The graph controls stay on a slim second line so the topology keeps the available height.
    auto *viewBar = new QWidget(this);
    viewBar->setObjectName("LiveMonitoringViewBar");
    m_viewControlsLayout = new QBoxLayout(QBoxLayout::TopToBottom, viewBar);
    m_viewControlsLayout->setContentsMargins(2, 0, 2, 0);
    m_viewControlsLayout->setSpacing(6);
    auto *viewLayout = new QHBoxLayout;
    viewLayout->setSpacing(8);
    m_viewOptionsLayout = new QBoxLayout(QBoxLayout::LeftToRight);
    m_viewOptionsLayout->setSpacing(8);
    m_viewControlsLayout->addLayout(viewLayout, 1);
    m_viewControlsLayout->addLayout(m_viewOptionsLayout);

    auto *topologyTitle = new QLabel(trWorkspace("CANLI AĞ"), viewBar);
    topologyTitle->setObjectName("WorkspaceTopologyTitle");
    viewLayout->addWidget(topologyTitle);

    m_viewSwitcher = new QComboBox(viewBar);
    m_viewSwitcher->setObjectName("WorkspaceViewSwitcher");
    m_viewSwitcher->addItem(youngLionIcon("network/router"), trWorkspace("Topoloji"), 0);
    m_viewSwitcher->addItem(youngLionIcon("interface/list"), trWorkspace("Cihaz listesi"), 1);
    m_viewSwitcher->setAccessibleName(trWorkspace("Canlı ağ görünümü"));
    m_viewSwitcher->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_viewSwitcher->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    viewLayout->addWidget(m_viewSwitcher);

    m_topologySummary = makeCaption(trWorkspace("%1 cihaz · %2 erişilebilir · %3 doğrulanmadı").arg(0).arg(0).arg(0), viewBar);
    m_topologySummary->setWordWrap(true);
    m_topologySummary->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_topologySummary->setObjectName("WorkspaceTopologySummary");
    viewLayout->addWidget(m_topologySummary, 1);

    m_showUnverified = new QCheckBox(trWorkspace("Bilinmeyenler"), viewBar);
    m_showUnverified->setToolTip(trWorkspace("Doğrulanamayan cihazları göster"));
    m_showUnverified->setObjectName("WorkspaceShowUnverified");
    m_showUnverified->setChecked(true);
    m_viewOptionsLayout->addWidget(m_showUnverified);

    m_animateConnections = new QCheckBox(trWorkspace("Animasyon"), viewBar);
    m_animateConnections->setToolTip(trWorkspace("Radar, cihaz ve bağlantı animasyonlarını göster. Efektler gerçek paket trafiğini göstermez."));
    m_animateConnections->setObjectName("WorkspaceAnimateConnections");
    m_animateConnections->setChecked(QSettings().value("monitor/animateConnections", true).toBool());
    m_viewOptionsLayout->addWidget(m_animateConnections);
    auto *visualButton=new QPushButton(trWorkspace("Görselleştirme"),viewBar);
    visualButton->setObjectName("WorkspaceVisualization");
    visualButton->setIcon(youngLionIcon("interface/settings"));
    if (!visualButton->icon().isNull()) {
        visualButton->setFixedWidth(34);
        visualButton->setText(QString());
    }
    m_viewOptionsLayout->addWidget(visualButton);
    connect(visualButton,&QPushButton::clicked,this,&WorkspacePage::openTopologySettings);

    auto *fitButton = new QPushButton(trWorkspace("Sığdır"), viewBar);
    fitButton->setObjectName("WorkspaceFitTopology");
    fitButton->setToolTip(trWorkspace("Bütün topolojiyi görünüme sığdır"));
    m_viewOptionsLayout->addWidget(fitButton);

    m_fullscreenButton = new QPushButton(trWorkspace("Tam ekran"), viewBar);
    m_fullscreenButton->setObjectName("WorkspaceFullscreen");
    m_fullscreenButton->setToolTip(trWorkspace("Canlı izlemeyi tam ekranda görüntüle"));
    m_viewOptionsLayout->addWidget(m_fullscreenButton);
    m_viewOptionsLayout->addStretch(1);
    layout->addWidget(viewBar);

    // The inspector is an overlay: selecting a device never permanently steals graph width.
    auto *topologySurface = new QWidget(this);
    topologySurface->setObjectName("WorkspaceTopologySurface");
    auto *surfaceLayout = new QGridLayout(topologySurface);
    surfaceLayout->setContentsMargins(0, 0, 0, 0);
    surfaceLayout->setSpacing(0);

    m_viewStack = new Motion::Stack(topologySurface);
    m_viewStack->setObjectName("WorkspaceLiveViewStack");
    m_topology = new LiveTopologyView(m_viewStack);
    m_topology->setVisualOptions(TopologyVisualOptions::load());
    m_deviceList = new LiveDeviceListView(m_viewStack);
    m_viewStack->addWidget(m_topology);
    m_viewStack->addWidget(m_deviceList);
    surfaceLayout->addWidget(m_viewStack, 0, 0);

    m_inspector = new QFrame(topologySurface);
    m_inspector->setObjectName("WorkspaceInspector");
    m_inspector->setMinimumWidth(210);
    m_inspector->setMaximumWidth(270);
    auto *inspectorLayout = new QVBoxLayout(m_inspector);
    inspectorLayout->setContentsMargins(12, 10, 12, 12);
    inspectorLayout->setSpacing(8);
    auto *inspectorHeader = new QHBoxLayout;
    auto *inspectorTitle = new QLabel(trWorkspace("SEÇİLİ CİHAZ"), m_inspector);
    inspectorTitle->setObjectName("WorkspaceInspectorTitle");
    inspectorHeader->addWidget(inspectorTitle);
    inspectorHeader->addStretch(1);
    auto *closeInspector = new QPushButton(QStringLiteral("×"), m_inspector);
    closeInspector->setObjectName("WorkspaceInspectorClose");
    closeInspector->setIcon(youngLionIcon("interface/close"));
    if (!closeInspector->icon().isNull()) closeInspector->setText(QString());
    closeInspector->setFixedSize(26, 26);
    closeInspector->setToolTip(trWorkspace("Cihaz ayrıntılarını kapat"));
    closeInspector->setAccessibleName(trWorkspace("Cihaz ayrıntılarını kapat"));
    inspectorHeader->addWidget(closeInspector);
    inspectorLayout->addLayout(inspectorHeader);
    m_selectedDeviceDetails = new QLabel(
        trWorkspace("Ayrıntıları görmek için topolojiden bir cihaz seçin."), m_inspector);
    m_selectedDeviceDetails->setObjectName("WorkspaceDeviceDetails");
    m_selectedDeviceDetails->setTextFormat(Qt::PlainText);
    m_selectedDeviceDetails->setWordWrap(true);
    m_selectedDeviceDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *inspectorScroll = new QScrollArea(m_inspector);
    inspectorScroll->setWidgetResizable(true);
    inspectorScroll->setFrameShape(QFrame::NoFrame);
    inspectorScroll->setMaximumHeight(190);
    inspectorScroll->setMinimumHeight(85);
    inspectorScroll->setWidget(m_selectedDeviceDetails);
    inspectorLayout->addWidget(inspectorScroll, 1);
    m_inspector->hide();
    surfaceLayout->addWidget(m_inspector, 0, 0, Qt::AlignRight | Qt::AlignTop);
    layout->addWidget(topologySurface, 1);

    connect(closeInspector, &QPushButton::clicked, this, [this] {
        m_selectedDeviceIp.clear();
        {
            const QSignalBlocker topologyBlocker(m_topology);
            const QSignalBlocker listBlocker(m_deviceList);
            m_topology->selectDevice({});
            m_deviceList->selectDevice({});
        }
        setSelectedDeviceDetails(nullptr);
        emit deviceSelected({});
    });

    connect(m_showUnverified, &QCheckBox::toggled, this, [this](bool enabled) {
        m_topology->setShowUnverified(enabled);
        m_deviceList->setShowUnverified(enabled);
        if (!m_selectedDeviceIp.isEmpty() && m_deviceList->selectedDevice().isEmpty()) {
            m_selectedDeviceIp.clear();
            const QSignalBlocker topologyBlocker(m_topology);
            m_topology->selectDevice({});
            setSelectedDeviceDetails(nullptr);
            emit deviceSelected({});
        }
    });
    connect(m_animateConnections, &QCheckBox::toggled, this, [this](bool enabled) {
        QSettings().setValue("monitor/animateConnections", enabled);
        m_topology->setAnimationEnabled(enabled && !m_reducedMotion);
    });
    connect(fitButton, &QPushButton::clicked, m_topology, &LiveTopologyView::fitTopology);
    connect(m_viewSwitcher, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, fitButton, visualButton](int index) {
        m_viewStack->switchTo(index);
        fitButton->setVisible(index == 0);
        visualButton->setVisible(index == 0);
        m_animateConnections->setVisible(index == 0);
        updateResponsiveLayout();
    });
    connect(m_topology, &LiveTopologyView::deviceSelected,
            this, &WorkspacePage::handleTopologySelection);
    connect(m_deviceList, &LiveDeviceListView::deviceSelected,
            this, &WorkspacePage::handleListSelection);
    connect(m_interfaceSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        m_interfaceSelector->setToolTip(index >= 0 ? m_interfaceSelector->currentText() : trWorkspace("Etkin IPv4 ağ arayüzü bulunamadı"));
        emit interfaceSelectionChanged(index);
    });
    connect(m_fullscreenButton, &QPushButton::clicked, this, [this] {
        emit fullscreenToggled(!m_fullscreen);
    });

    m_topology->setAnimationEnabled(m_animateConnections->isChecked() && !m_reducedMotion);
    m_topology->setShowUnverified(m_showUnverified->isChecked());

    connect(m_toggleButton, &QPushButton::clicked, this, [this] {
        if (m_active)
            emit stopRequested();
        else
            emit startRequested();
    });
    retranslate();
    updateResponsiveLayout();
}

int WorkspacePage::intervalSeconds() const
{
    return m_interval->value();
}

bool WorkspacePage::recordHistory() const
{
    return m_recordHistory->isChecked();
}

void WorkspacePage::setIntervalSeconds(int seconds)
{
    m_interval->setValue(qBound(m_interval->minimum(), seconds, m_interval->maximum()));
}

void WorkspacePage::setRecordHistory(bool enabled)
{
    m_recordHistory->setChecked(enabled);
}

void WorkspacePage::setSessionState(SessionDisplayState state, bool active, bool startEnabled,
                                    const QString &scope, int remainingSeconds,
                                    quint64 completedCycles, const QDateTime &lastCompletedUtc)
{
    m_active = active;
    m_startEnabled = startEnabled;
    if (state == SessionDisplayState::Starting && m_sessionState != state) {
        m_scanCompleted=0; m_scanTotal=0;
    }
    const bool completedRound = completedCycles > m_cycleCount;
    m_sessionState = state;
    m_sessionScope = scope;
    m_remainingSeconds = remainingSeconds;
    m_cycleCount = completedCycles;
    m_lastCycleUtc = lastCompletedUtc;
    renderSession();
    if (completedRound && !m_reducedMotion) Motion::flash(m_completedCycles);
    updateControls();
}

void WorkspacePage::renderSession()
{
    const auto locale = QLocale();
    m_scope->setText(m_sessionScope);
    m_scope->setToolTip(m_sessionScope);
    m_completedCycles->setText(trWorkspace("%1 tur").arg(locale.toString(m_cycleCount)));

    switch (m_sessionState) {
    case SessionDisplayState::Stopped:
        m_status->setText(trWorkspace("İzleme kapalı"));
        break;
    case SessionDisplayState::Starting:
        m_status->setText(trWorkspace("Başlatılıyor…"));
        break;
    case SessionDisplayState::Scanning:
        m_status->setText(m_scanTotal ? trWorkspace("Tarama sürüyor · %1/%2").arg(locale.toString(m_scanCompleted),locale.toString(m_scanTotal)) : trWorkspace("Tarama sürüyor"));
        break;
    case SessionDisplayState::Waiting:
        m_status->setText(trWorkspace("Sonraki tarama %1 s").arg(locale.toString(m_remainingSeconds)));
        break;
    case SessionDisplayState::Stopping:
        m_status->setText(trWorkspace("Durduruluyor…"));
        break;
    }

    if (m_sessionState == SessionDisplayState::Starting || m_sessionState == SessionDisplayState::Scanning) {
        m_progressStrip->setProgress(m_scanTotal ? qreal(m_scanCompleted)/m_scanTotal : 0, m_scanTotal == 0);
    } else if (m_sessionState == SessionDisplayState::Waiting) {
        m_progressStrip->setProgress(qBound(0.0, 1.0-qreal(qMax(0,m_remainingSeconds))/qMax(1,m_interval->value()), 1.0), false);
    } else {
        m_progressStrip->setProgress(0,false);
    }
    const QString lastText = m_lastCycleUtc.isValid()
        ? locale.toString(m_lastCycleUtc.toLocalTime(), QLocale::ShortFormat)
        : QStringLiteral("—");
    m_lastCompleted->setText(trWorkspace("Son tur: %1").arg(lastText));
    m_lastCompleted->setToolTip(m_lastCycleUtc.isValid()
        ? locale.toString(m_lastCycleUtc.toLocalTime(), QLocale::LongFormat) : QString());
    const QString state = m_sessionState == SessionDisplayState::Stopped ? QStringLiteral("idle") :
        m_sessionState == SessionDisplayState::Stopping ? QStringLiteral("stopping") : QStringLiteral("active");
    if (m_status->property("sessionState").toString() != state) {
        m_status->setProperty("sessionState", state);
        m_status->style()->unpolish(m_status);
        m_status->style()->polish(m_status);
    }
    m_status->setToolTip(QStringLiteral("%1 · %2 · %3")
        .arg(m_sessionScope.isEmpty() ? trWorkspace("Ağ kapsamı yok") : m_sessionScope,
             m_completedCycles->text(), lastText));
}

void WorkspacePage::retranslate()
{
    const auto setLabel = [this](const char *name, const char *source) {
        if (auto *label = findChild<QLabel *>(QString::fromLatin1(name)))
            label->setText(trWorkspace(source));
    };
    setLabel("WorkspaceIntervalLabel", "ARALIK");
    setLabel("WorkspaceAdapterLabel", "AĞ");
    setLabel("WorkspaceTopologyTitle", "CANLI AĞ");
    setLabel("WorkspaceInspectorTitle", "SEÇİLİ CİHAZ");
    m_toggleButton->setText(m_active
        ? trWorkspace("Canlı izlemeyi durdur") : trWorkspace("Canlı izlemeyi başlat"));
    m_recordHistory->setText(trWorkspace("Geçmiş"));
    m_recordHistory->setToolTip(trWorkspace("Etkin olduğunda tamamlanan her tur tarama geçmişine eklenir."));
    m_progressStrip->setAccessibleName(trWorkspace("Canlı tarama ilerlemesi"));
    m_interval->setLocale(QLocale());
    m_interval->setSuffix(trWorkspace(" s"));
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    m_interval->setAccessibleName(trWorkspace("ARALIK"));
    m_interfaceSelector->setAccessibleName(trWorkspace("Canlı izleme için kullanılacak ağ arayüzü"));
    m_interfaceSelector->setToolTip(m_interfaceSelector->count() ? m_interfaceSelector->currentText() : trWorkspace("Etkin IPv4 ağ arayüzü bulunamadı"));
    if (auto *fit = findChild<QPushButton *>(QStringLiteral("WorkspaceFitTopology"))) {
        fit->setText(trWorkspace("Sığdır"));
        fit->setToolTip(trWorkspace("Bütün topolojiyi görünüme sığdır"));
    }
    m_showUnverified->setText(trWorkspace("Bilinmeyenler"));
    m_showUnverified->setToolTip(trWorkspace("Doğrulanamayan cihazları göster"));
    if (auto *visual=findChild<QPushButton *>(QStringLiteral("WorkspaceVisualization"))) {
        const bool iconOnly = !visual->icon().isNull();
        visual->setText(iconOnly ? QString() : trWorkspace("Görselleştirme"));
        visual->setMinimumWidth(iconOnly ? 34 : 0);
        visual->setMaximumWidth(iconOnly ? 34 : QWIDGETSIZE_MAX);
        visual->setAccessibleName(trWorkspace("Görselleştirme"));
        visual->setToolTip(trWorkspace("Topoloji görünümünü ve efektlerini düzenle"));
    }
    m_animateConnections->setText(trWorkspace("Animasyon"));
    m_animateConnections->setToolTip(trWorkspace("Radar, cihaz ve bağlantı animasyonlarını göster. Efektler gerçek paket trafiğini göstermez."));
    m_fullscreenButton->setText(m_fullscreen
        ? trWorkspace("Pencere moduna dön") : trWorkspace("Tam ekran"));
    m_fullscreenButton->setToolTip(m_fullscreen ? trWorkspace("Tam ekrandan çık") : trWorkspace("Canlı izlemeyi tam ekranda görüntüle"));
    renderSession();
    if (auto *close = findChild<QPushButton *>(QStringLiteral("WorkspaceInspectorClose"))) {
        close->setToolTip(trWorkspace("Cihaz ayrıntılarını kapat"));
        close->setAccessibleName(trWorkspace("Cihaz ayrıntılarını kapat"));
    }
    m_topology->retranslate();
    m_deviceList->retranslate();
    const QSignalBlocker switcherBlocker(m_viewSwitcher);
    m_viewSwitcher->setItemText(0, trWorkspace("Topoloji"));
    m_viewSwitcher->setItemText(1, trWorkspace("Cihaz listesi"));
    m_viewSwitcher->setAccessibleName(trWorkspace("Canlı ağ görünümü"));
    setSelectedDeviceDetails(m_selectedDevice ? &*m_selectedDevice : nullptr);
    const QString summary = m_topology->summary();
    m_topologySummary->setToolTip(summary);
    m_topologySummary->setText(summary);
    updateControls();
    updateResponsiveLayout();
}

void WorkspacePage::setStartEnabled(bool enabled)
{
    if (m_startEnabled == enabled)
        return;
    m_startEnabled = enabled;
    updateControls();
}

void WorkspacePage::setTopologySnapshot(const QVector<Device> &devices, const QHostAddress &scope,
                                         int prefix, int interfaceIndex,
                                         const QVector<TopologyRoute> &routes, bool monitoringActive)
{
    m_topology->setSnapshot(devices, scope, prefix, interfaceIndex, routes, monitoringActive);
    m_deviceList->setSnapshot(devices, scope, prefix);
    if (!m_selectedDeviceIp.isEmpty()) {
        const QSignalBlocker topologyBlocker(m_topology);
        const QSignalBlocker listBlocker(m_deviceList);
        m_topology->selectDevice(m_selectedDeviceIp);
        m_deviceList->selectDevice(m_selectedDeviceIp);
        if (m_deviceList->selectedDevice().isEmpty()) {
            m_selectedDeviceIp.clear();
            m_topology->selectDevice({});
            setSelectedDeviceDetails(nullptr);
        }
    }
    if (!m_selectedDeviceIp.isEmpty()) {
        const auto selected = std::find_if(devices.cbegin(), devices.cend(), [this](const Device &device) {
            return device.address.toString() == m_selectedDeviceIp;
        });
        if (selected != devices.cend()) setSelectedDeviceDetails(&*selected);
    }
    const QString summary = m_topology->summary();
    m_topologySummary->setToolTip(summary);
    m_topologySummary->setText(summary);
}

void WorkspacePage::selectDevice(const QString &ip)
{
    m_selectedDeviceIp = ip;
    const QSignalBlocker topologyBlocker(m_topology);
    const QSignalBlocker listBlocker(m_deviceList);
    m_topology->selectDevice(ip);
    m_deviceList->selectDevice(ip);
    if (m_deviceList->selectedDevice().isEmpty()) {
        m_selectedDeviceIp.clear();
        setSelectedDeviceDetails(nullptr);
    }
}

QString WorkspacePage::selectedDevice() const
{
    return m_selectedDeviceIp;
}

int WorkspacePage::activeViewIndex() const
{
    return m_viewStack->currentIndex();
}

void WorkspacePage::handleTopologySelection(const QString &ip)
{
    if (m_selectedDeviceIp == ip)
        return;
    m_selectedDeviceIp = ip;
    const QSignalBlocker listBlocker(m_deviceList);
    m_deviceList->selectDevice(ip);
    emit deviceSelected(ip);
}

void WorkspacePage::handleListSelection(const QString &ip)
{
    if (m_selectedDeviceIp == ip)
        return;
    m_selectedDeviceIp = ip;
    const QSignalBlocker topologyBlocker(m_topology);
    m_topology->selectDevice(ip);
    emit deviceSelected(ip);
}

void WorkspacePage::setSelectedDeviceDetails(const Device *device)
{
    if (!device) {
        m_selectedDevice.reset();
        m_selectedDeviceDetails->setProperty("hasDevice", false);
        m_selectedDeviceDetails->setText(
            trWorkspace("Ayrıntıları görmek için topolojiden bir cihaz seçin."));
        m_inspector->hide();
        return;
    }
    const bool revealing = !m_inspector->isVisible();
    m_selectedDevice = *device;
    m_selectedDeviceDetails->setProperty("hasDevice", true);
    const auto status = device->notObservedInLatestScan ? trWorkspace("Son tamamlanan taramada gözlemlenmedi")
        : device->reachability == DeviceReachability::Reachable ? trWorkspace("Erişilebilir") : trWorkspace("Şu anda doğrulanmadı");
    QStringList lines{device->address.toString(), status};
    if (!device->hostname.isEmpty()) lines.append(device->hostname);
    if (!device->vendor.isEmpty()) lines.append(device->vendor);
    if (!device->macAddress.isEmpty()) lines.append(trWorkspace("MAC: %1").arg(device->macAddress));
    m_selectedDeviceDetails->setText(lines.join(QLatin1Char('\n')));
    m_inspector->show();
    m_inspector->raise();
    if (revealing && !m_reducedMotion) Motion::flash(m_inspector);
}

void WorkspacePage::setFullscreenMode(bool enabled)
{
    if (m_fullscreen == enabled)
        return;
    m_fullscreen = enabled;
    m_fullscreenButton->setText(enabled
        ? trWorkspace("Pencere moduna dön") : trWorkspace("Tam ekran"));
    m_fullscreenButton->setToolTip(enabled
        ? trWorkspace("Tam ekrandan çık") : trWorkspace("Canlı izlemeyi tam ekranda görüntüle"));
    updateResponsiveLayout();
}

void WorkspacePage::setNetworkInterfaces(const QStringList &labels, const QStringList &cidrs,
                                         int currentIndex)
{
    const QSignalBlocker blocker(m_interfaceSelector);
    m_interfaceSelector->clear();
    const int count = static_cast<int>(qMin(labels.size(), cidrs.size()));
    for (int i = 0; i < count; ++i)
        {
            m_interfaceSelector->addItem(labels.at(i), cidrs.at(i));
            m_interfaceSelector->setItemData(i, labels.at(i), Qt::ToolTipRole);
        }
    if (count > 0)
        m_interfaceSelector->setCurrentIndex(qBound(0, currentIndex, count - 1));
    m_interfaceSelector->setEnabled(!m_active && count > 1);
    m_interfaceSelector->setToolTip(count > 0
        ? m_interfaceSelector->currentText()
        : trWorkspace("Etkin IPv4 ağ arayüzü bulunamadı"));
}

void WorkspacePage::setSelectedInterfaceIndex(int index)
{
    if (index < 0 || index >= m_interfaceSelector->count()
        || m_interfaceSelector->currentIndex() == index)
        return;
    const QSignalBlocker blocker(m_interfaceSelector);
    m_interfaceSelector->setCurrentIndex(index);
    m_interfaceSelector->setToolTip(m_interfaceSelector->currentText());
}

void WorkspacePage::updateControls()
{
    m_toggleButton->setText(m_active
        ? trWorkspace("Canlı izlemeyi durdur")
        : trWorkspace("Canlı izlemeyi başlat"));
    const QColor iconColor = m_toggleButton->palette().color(QPalette::ButtonText);
    const QString iconKey = QString::number(m_active) + iconColor.name();
    if (m_toggleButton->property("iconKey").toString() != iconKey) {
        m_toggleButton->setIcon(youngLionIcon(m_active ? "media/stop" : "media/play", iconColor));
        m_toggleButton->setProperty("iconKey", iconKey);
    }
    m_toggleButton->setAccessibleName(m_toggleButton->text());
    m_toggleButton->setMinimumWidth(qMax(130,m_toggleButton->sizeHint().width()));
    m_toggleButton->setEnabled((m_active || m_startEnabled) && m_sessionState != SessionDisplayState::Stopping);
    m_interval->setEnabled(!m_active && m_startEnabled);
    m_recordHistory->setEnabled(!m_active && m_startEnabled);
    m_interfaceSelector->setEnabled(!m_active && m_interfaceSelector->count() > 1);
}

void WorkspacePage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateResponsiveLayout();
}

void WorkspacePage::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::StyleChange || event->type() == QEvent::PaletteChange
        || event->type() == QEvent::FontChange) {
        QTimer::singleShot(0, this, [this] { updateControls(); updateResponsiveLayout(); });
    }
}

void WorkspacePage::updateResponsiveLayout()
{
    if (!m_sessionActionsLayout || !m_viewControlsLayout || !m_viewOptionsLayout) return;
    // Measure the actual translated controls, rather than assuming English widths.
    const int available = qMax(0, width() - 26);
    const auto horizontalFits = [available](QBoxLayout *layout) {
        int required = 0;
        for (int i=0; i<layout->count(); ++i) required += layout->itemAt(i)->sizeHint().width();
        required += qMax(0, layout->count()-1)*layout->spacing();
        return required <= available;
    };
    const auto sessionDirection = horizontalFits(m_sessionActionsLayout) ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    if (m_sessionActionsLayout->direction() != sessionDirection) m_sessionActionsLayout->setDirection(sessionDirection);
    // The summary can wrap; keep its line separate when the controls need the width.
    const auto viewDirection = width() >= 1050 && horizontalFits(m_viewControlsLayout)
        ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    if (m_viewControlsLayout->direction() != viewDirection) m_viewControlsLayout->setDirection(viewDirection);
}

void WorkspacePage::setReducedMotion(bool enabled)
{
    m_reducedMotion = enabled;
    if (enabled) m_viewStack->cancelTransition();
    m_animateConnections->setEnabled(!enabled);
    m_topology->setAnimationEnabled(m_animateConnections->isChecked() && !enabled);
    m_progressStrip->refreshMotion();
}

void WorkspacePage::setScanProgress(quint32 completed, quint32 total)
{
    if (m_sessionState != SessionDisplayState::Starting && m_sessionState != SessionDisplayState::Scanning) return;
    m_scanTotal=total;
    m_scanCompleted=qMin(completed,total);
    renderSession();
}

void WorkspacePage::openTopologySettings()
{
    QDialog dialog(this);
    dialog.setWindowTitle(trWorkspace("Topoloji görselleştirmesi"));
    dialog.setObjectName("TopologySettingsDialog");
    dialog.resize(560, 540);
    auto *outerLayout=new QVBoxLayout(&dialog);
    outerLayout->setContentsMargins(16, 16, 16, 16);
    outerLayout->setSpacing(12);
    auto *scroll=new QScrollArea(&dialog);
    scroll->setObjectName("SettingsScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content=new QWidget;
    content->setObjectName("SettingsContent");
    auto *layout=new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(12);
    scroll->setWidget(content);
    outerLayout->addWidget(scroll, 1);
    auto *description=new QLabel(trWorkspace("Efektler dekoratiftir; gerçek paket trafiğini veya fiziksel bağlantıları göstermez."),&dialog);
    description->setWordWrap(true);
    description->setObjectName("MetricHint");
    layout->addWidget(description);
    auto *formPanel=new QFrame(content);
    formPanel->setObjectName("Panel");
    auto *form=new QFormLayout(formPanel);
    form->setContentsMargins(14, 12, 14, 12);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addWidget(formPanel);
    auto options=m_topology->visualOptions();
    auto *mode=new QComboBox(&dialog);
    mode->setObjectName("TopologyStyle");
    mode->addItem(trWorkspace("Klasik"),int(TopologyStyle::Classic));
    mode->addItem(QStringLiteral("Radar Pulse"),int(TopologyStyle::RadarPulse));
    mode->addItem(QStringLiteral("Neural Mesh"),int(TopologyStyle::NeuralMesh));
    mode->addItem(QStringLiteral("Aurora Depth"),int(TopologyStyle::AuroraDepth));
    mode->setCurrentIndex(mode->findData(int(options.style)));
    form->addRow(trWorkspace("Görselleştirme modu"),mode);
    auto *animation=new QCheckBox(trWorkspace("Gelişmiş animasyonlar"),&dialog);
    animation->setChecked(m_animateConnections->isChecked());
    animation->setEnabled(!m_reducedMotion);
    auto *effectsPanel=new QFrame(content);
    effectsPanel->setObjectName("Panel");
    auto *effectsLayout=new QVBoxLayout(effectsPanel);
    effectsLayout->setContentsMargins(14, 12, 14, 12);
    effectsLayout->setSpacing(8);
    effectsLayout->addWidget(animation);
    layout->addWidget(effectsPanel);
    auto makeCheck=[&](const char *label,bool value) {
        auto *control=new QCheckBox(trWorkspace(label),effectsPanel);
        control->setChecked(value);effectsLayout->addWidget(control);return control;
    };
    auto *orbit=makeCheck("Cihazların yörünge hareketi",options.orbit);
    auto *particles=makeCheck("Dinamik parçacıklar",options.particles);
    auto *glow=makeCheck("Işık ve halka efektleri",options.glow);
    auto *links=makeCheck("Hareketli bağlantılar",options.animatedLinks);
    auto *adaptive=makeCheck("Adaptif performans",options.adaptive);
    auto *speed=new QSpinBox(&dialog);
    speed->setRange(25,200);speed->setSingleStep(25);speed->setSuffix(" %");speed->setValue(options.speed);
    form->addRow(trWorkspace("Animasyon hızı"),speed);
    auto *intensity=new QSpinBox(&dialog);
    intensity->setRange(0,100);intensity->setSuffix(" %");intensity->setValue(options.intensity);
    form->addRow(trWorkspace("Efekt yoğunluğu"),intensity);
    auto *fps=new QComboBox(&dialog);
    fps->addItem(trWorkspace("Otomatik (ekran ve yük)"),0);
    QVector<int> limits{30,60,90,120,144,165,200,240};
    const int refresh=qBound(24,qRound(m_topology->displayRefreshRate()),240);
    if (!limits.contains(refresh)) limits.append(refresh);
    if (options.fps>0 && !limits.contains(options.fps)) limits.append(options.fps);
    std::sort(limits.begin(),limits.end());
    for (int value:limits) fps->addItem(QString::number(value),value);
    fps->setCurrentIndex(fps->findData(options.fps));
    form->addRow(trWorkspace("FPS sınırı"),fps);
    auto *fpsHint=new QLabel(trWorkspace("Ekran: %1 Hz · Animasyon hedefi: %2 FPS").arg(QLocale().toString(m_topology->displayRefreshRate(),'f',1),QLocale().toString(m_topology->animationTargetFps())),&dialog);
    fpsHint->setWordWrap(true);fpsHint->setObjectName("MetricHint");layout->addWidget(fpsHint);
    auto *fpsTimer=new QTimer(&dialog);fpsTimer->setInterval(1000);
    connect(fpsTimer,&QTimer::timeout,&dialog,[this,fpsHint] {
        fpsHint->setText(trWorkspace("Ekran: %1 Hz · Animasyon hedefi: %2 FPS").arg(QLocale().toString(m_topology->displayRefreshRate(),'f',1),QLocale().toString(m_topology->animationTargetFps())));
    });fpsTimer->start();
    auto *renderer=new QComboBox(&dialog);
    renderer->setObjectName("TopologyRenderer");
    renderer->addItem(trWorkspace("Otomatik (CPU)"),int(TopologyRenderer::Automatic));
    renderer->addItem(trWorkspace("CPU — QPainter"),int(TopologyRenderer::Cpu));
    renderer->addItem(trWorkspace("OpenGL — Deneysel"),int(TopologyRenderer::OpenGL));
    renderer->setCurrentIndex(renderer->findData(int(options.renderer)));
    form->addRow(trWorkspace("Çizim motoru"),renderer);
    auto *rendererHint=new QLabel(m_topology->rendererStatus(),&dialog);
    rendererHint->setWordWrap(true);rendererHint->setObjectName("MetricHint");layout->addWidget(rendererHint);
    auto *gpuHint=new QLabel(trWorkspace("OpenGL yalnızca desteklenen oturumlarda denenir; başarısız olursa CPU çizimine dönülür."),&dialog);
    gpuHint->setWordWrap(true);gpuHint->setObjectName("MetricHint");layout->addWidget(gpuHint);
    layout->addStretch();
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(trWorkspace("Uygula"));
    buttons->button(QDialogButtonBox::Cancel)->setText(trWorkspace("İptal"));
    buttons->button(QDialogButtonBox::Ok)->setObjectName("Primary");
    outerLayout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    const auto updateEnabled=[&] {
        const bool advanced=mode->currentData().toInt()!=int(TopologyStyle::Classic);
        const bool moving=advanced&&animation->isChecked()&&!m_reducedMotion;
        for(auto *check:{orbit,particles,links,adaptive}) check->setEnabled(moving);
        speed->setEnabled(moving);fps->setEnabled(moving);
        glow->setEnabled(advanced);intensity->setEnabled(advanced);
    };
    connect(mode,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,updateEnabled);
    connect(animation,&QCheckBox::toggled,&dialog,updateEnabled);
    updateEnabled();
    if(dialog.exec()!=QDialog::Accepted) return;
    options.style=TopologyStyle(mode->currentData().toInt());
    options.renderer=TopologyRenderer(renderer->currentData().toInt());
    options.orbit=orbit->isChecked();options.particles=particles->isChecked();
    options.glow=glow->isChecked();options.animatedLinks=links->isChecked();
    options.adaptive=adaptive->isChecked();options.speed=speed->value();
    options.intensity=intensity->value();options.fps=fps->currentData().toInt();
    options.normalize();options.save();
    m_topology->setVisualOptions(options);
    m_animateConnections->setChecked(animation->isChecked());
}
