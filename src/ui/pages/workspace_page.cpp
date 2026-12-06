#include "workspace_page.h"
#include "../widgets/live_topology_view.h"
#include "../widgets/live_device_list_view.h"
#include "../widgets/younglion_icons.h"

#include <QCheckBox>
#include <QComboBox>
#include <QStackedWidget>
#include <QSignalBlocker>
#include <QCoreApplication>
#include <QFrame>
#include <QFontMetrics>
#include <QLocale>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QSettings>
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

    // One compact session bar replaces the old title, description and two large cards.
    auto *sessionBar = new QFrame(this);
    sessionBar->setObjectName("LiveMonitoringToolbar");
    auto *sessionLayout = new QHBoxLayout(sessionBar);
    sessionLayout->setContentsMargins(10, 7, 10, 7);
    sessionLayout->setSpacing(10);

    auto *adapterLabel = makeCaption(trWorkspace("AĞ"), sessionBar);
    adapterLabel->setObjectName("WorkspaceAdapterLabel");
    m_interfaceSelector = new QComboBox(sessionBar);
    m_interfaceSelector->setObjectName("WorkspaceInterfaceSelector");
    m_interfaceSelector->setMinimumWidth(125);
    m_interfaceSelector->setMaximumWidth(150);
    m_interfaceSelector->setToolTip(trWorkspace("Canlı izleme için kullanılacak ağ arayüzü"));
    adapterLabel->setBuddy(m_interfaceSelector);
    sessionLayout->addWidget(adapterLabel);
    sessionLayout->addWidget(m_interfaceSelector);

    m_toggleButton = new QPushButton(trWorkspace("Canlı izlemeyi başlat"), sessionBar);
    m_toggleButton->setObjectName("Primary");
    m_toggleButton->setIconSize(QSize(20, 20));
    m_toggleButton->setMinimumWidth(130);
    m_toggleButton->setMinimumHeight(34);
    sessionLayout->addWidget(m_toggleButton);

    auto *intervalLabel = makeCaption(trWorkspace("ARALIK"), sessionBar);
    intervalLabel->setObjectName("WorkspaceIntervalLabel");
    m_interval = new QSpinBox(sessionBar);
    m_interval->setObjectName("WorkspaceInterval");
    m_interval->setRange(1, 300);
    m_interval->setValue(5);
    m_interval->setSuffix(trWorkspace(" s"));
    m_interval->setFixedWidth(72);
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    intervalLabel->setBuddy(m_interval);
    sessionLayout->addWidget(intervalLabel);
    sessionLayout->addWidget(m_interval);

    m_recordHistory = new QCheckBox(trWorkspace("Geçmiş"), sessionBar);
    m_recordHistory->setObjectName("WorkspaceRecordHistory");
    m_recordHistory->setChecked(true);
    m_recordHistory->setToolTip(
        trWorkspace("Etkin olduğunda tamamlanan her tur tarama geçmişine eklenir."));
    sessionLayout->addWidget(m_recordHistory);
    sessionLayout->addSpacing(6);

    m_status = makeValue(trWorkspace("İzleme kapalı"), sessionBar);
    m_status->setObjectName("WorkspaceStatus");
    m_status->setMinimumWidth(90);
    sessionLayout->addWidget(m_status);

    // Detailed session metadata remains available as a tooltip instead of consuming graph width.
    m_scope = makeCaption(QString(), sessionBar);
    m_scope->setObjectName("WorkspaceScope");
    m_scope->hide();
    m_completedCycles = makeCaption(trWorkspace("%1 tur").arg(0), sessionBar);
    m_completedCycles->setObjectName("WorkspaceCompletedCycles");
    m_completedCycles->hide();
    m_lastCompleted = makeCaption(QStringLiteral("—"), sessionBar);
    m_lastCompleted->setObjectName("WorkspaceLastCompleted");
    m_lastCompleted->hide();
    sessionLayout->addStretch(1);
    layout->addWidget(sessionBar);

    // The graph controls stay on a slim second line so the topology keeps the available height.
    auto *viewBar = new QWidget(this);
    viewBar->setObjectName("LiveMonitoringViewBar");
    auto *viewLayout = new QHBoxLayout(viewBar);
    viewLayout->setContentsMargins(2, 0, 2, 0);
    viewLayout->setSpacing(9);

    auto *topologyTitle = new QLabel(trWorkspace("CANLI AĞ"), viewBar);
    topologyTitle->setObjectName("WorkspaceTopologyTitle");
    viewLayout->addWidget(topologyTitle);

    m_viewSwitcher = new QComboBox(viewBar);
    m_viewSwitcher->setObjectName("WorkspaceViewSwitcher");
    m_viewSwitcher->addItem(youngLionIcon("network/router"), trWorkspace("Topoloji"), 0);
    m_viewSwitcher->addItem(youngLionIcon("interface/list"), trWorkspace("Cihaz listesi"), 1);
    m_viewSwitcher->setAccessibleName(trWorkspace("Canlı ağ görünümü"));
    m_viewSwitcher->setMaximumWidth(105);
    viewLayout->addWidget(m_viewSwitcher);

    m_topologySummary = makeCaption(trWorkspace("%1 cihaz · %2 erişilebilir · %3 doğrulanmadı").arg(0).arg(0).arg(0), viewBar);
    m_topologySummary->setMaximumWidth(120);
    m_topologySummary->setObjectName("WorkspaceTopologySummary");
    viewLayout->addWidget(m_topologySummary);
    viewLayout->addStretch(1);

    m_showUnverified = new QCheckBox(trWorkspace("Bilinmeyenler"), viewBar);
    m_showUnverified->setToolTip(trWorkspace("Doğrulanamayan cihazları göster"));
    m_showUnverified->setObjectName("WorkspaceShowUnverified");
    m_showUnverified->setChecked(true);
    viewLayout->addWidget(m_showUnverified);

    m_animateConnections = new QCheckBox(trWorkspace("Animasyon"), viewBar);
    m_animateConnections->setToolTip(trWorkspace("Bağlantı animasyonunu etkinleştir"));
    m_animateConnections->setObjectName("WorkspaceAnimateConnections");
    m_animateConnections->setChecked(QSettings().value("monitor/animateConnections", true).toBool());
    viewLayout->addWidget(m_animateConnections);

    auto *fitButton = new QPushButton(trWorkspace("Sığdır"), viewBar);
    fitButton->setMaximumWidth(60);
    fitButton->setObjectName("WorkspaceFitTopology");
    fitButton->setToolTip(trWorkspace("Bütün topolojiyi görünüme sığdır"));
    viewLayout->addWidget(fitButton);

    m_fullscreenButton = new QPushButton(trWorkspace("Tam ekran"), viewBar);
    m_fullscreenButton->setMaximumWidth(82);
    m_fullscreenButton->setObjectName("WorkspaceFullscreen");
    m_fullscreenButton->setToolTip(trWorkspace("Canlı izlemeyi tam ekranda görüntüle"));
    viewLayout->addWidget(m_fullscreenButton);
    layout->addWidget(viewBar);

    // The inspector is an overlay: selecting a device never permanently steals graph width.
    auto *topologySurface = new QWidget(this);
    topologySurface->setObjectName("WorkspaceTopologySurface");
    auto *surfaceLayout = new QGridLayout(topologySurface);
    surfaceLayout->setContentsMargins(0, 0, 0, 0);
    surfaceLayout->setSpacing(0);

    m_viewStack = new QStackedWidget(topologySurface);
    m_viewStack->setObjectName("WorkspaceLiveViewStack");
    m_topology = new LiveTopologyView(m_viewStack);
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
    inspectorLayout->addWidget(m_selectedDeviceDetails, 1);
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
        m_topology->setAnimationEnabled(enabled);
    });
    connect(fitButton, &QPushButton::clicked, m_topology, &LiveTopologyView::fitTopology);
    connect(m_viewSwitcher, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, fitButton](int index) {
        m_viewStack->setCurrentIndex(index);
        fitButton->setVisible(index == 0);
    });
    connect(m_topology, &LiveTopologyView::deviceSelected,
            this, &WorkspacePage::handleTopologySelection);
    connect(m_deviceList, &LiveDeviceListView::deviceSelected,
            this, &WorkspacePage::handleListSelection);
    connect(m_interfaceSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &WorkspacePage::interfaceSelectionChanged);
    connect(m_fullscreenButton, &QPushButton::clicked, this, [this] {
        emit fullscreenToggled(!m_fullscreen);
    });

    m_topology->setAnimationEnabled(m_animateConnections->isChecked());
    m_topology->setShowUnverified(m_showUnverified->isChecked());

    connect(m_toggleButton, &QPushButton::clicked, this, [this] {
        if (m_active)
            emit stopRequested();
        else
            emit startRequested();
    });
    updateControls();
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
    m_sessionState = state;
    m_sessionScope = scope;
    m_remainingSeconds = remainingSeconds;
    m_cycleCount = completedCycles;
    m_lastCycleUtc = lastCompletedUtc;
    renderSession();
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
        m_status->setText(trWorkspace("Tarama sürüyor"));
        break;
    case SessionDisplayState::Waiting:
        m_status->setText(trWorkspace("Sonraki tarama %1 s").arg(locale.toString(m_remainingSeconds)));
        break;
    case SessionDisplayState::Stopping:
        m_status->setText(trWorkspace("Durduruluyor…"));
        break;
    }

    const QString lastText = m_lastCycleUtc.isValid()
        ? locale.toString(m_lastCycleUtc.toLocalTime(), QLocale::ShortFormat)
        : QStringLiteral("—");
    m_lastCompleted->setText(lastText);
    m_lastCompleted->setToolTip(m_lastCycleUtc.isValid()
        ? locale.toString(m_lastCycleUtc.toLocalTime(), QLocale::LongFormat) : QString());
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
    m_interval->setLocale(QLocale());
    m_interval->setSuffix(trWorkspace(" s"));
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    m_interval->setAccessibleName(trWorkspace("ARALIK"));
    m_interfaceSelector->setAccessibleName(trWorkspace("Canlı izleme için kullanılacak ağ arayüzü"));
    m_interfaceSelector->setToolTip(m_interfaceSelector->count() ? m_interfaceSelector->currentData().toString() : trWorkspace("Etkin IPv4 ağ arayüzü bulunamadı"));
    if (auto *fit = findChild<QPushButton *>(QStringLiteral("WorkspaceFitTopology"))) {
        fit->setText(trWorkspace("Sığdır"));
        fit->setToolTip(trWorkspace("Bütün topolojiyi görünüme sığdır"));
    }
    m_showUnverified->setText(trWorkspace("Bilinmeyenler"));
    m_showUnverified->setToolTip(trWorkspace("Doğrulanamayan cihazları göster"));
    m_animateConnections->setText(trWorkspace("Animasyon"));
    m_animateConnections->setToolTip(trWorkspace("Bağlantı animasyonunu etkinleştir"));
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
    m_topologySummary->setText(QFontMetrics(m_topologySummary->font())
        .elidedText(summary, Qt::ElideRight, m_topologySummary->maximumWidth()));
    updateControls();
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
    const QString summary = m_topology->summary();
    m_topologySummary->setToolTip(summary);
    m_topologySummary->setText(QFontMetrics(m_topologySummary->font())
        .elidedText(summary, Qt::ElideRight, m_topologySummary->maximumWidth()));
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
}

void WorkspacePage::setNetworkInterfaces(const QStringList &labels, const QStringList &cidrs,
                                         int currentIndex)
{
    const QSignalBlocker blocker(m_interfaceSelector);
    m_interfaceSelector->clear();
    const int count = static_cast<int>(qMin(labels.size(), cidrs.size()));
    for (int i = 0; i < count; ++i)
        m_interfaceSelector->addItem(labels.at(i), cidrs.at(i));
    if (count > 0)
        m_interfaceSelector->setCurrentIndex(qBound(0, currentIndex, count - 1));
    m_interfaceSelector->setEnabled(count > 1);
    m_interfaceSelector->setToolTip(count > 0
        ? m_interfaceSelector->currentData().toString()
        : trWorkspace("Etkin IPv4 ağ arayüzü bulunamadı"));
}

void WorkspacePage::setSelectedInterfaceIndex(int index)
{
    if (index < 0 || index >= m_interfaceSelector->count()
        || m_interfaceSelector->currentIndex() == index)
        return;
    const QSignalBlocker blocker(m_interfaceSelector);
    m_interfaceSelector->setCurrentIndex(index);
    m_interfaceSelector->setToolTip(m_interfaceSelector->currentData().toString());
}

void WorkspacePage::updateControls()
{
    m_toggleButton->setText(m_active
        ? trWorkspace("Canlı izlemeyi durdur")
        : trWorkspace("Canlı izlemeyi başlat"));
    if (m_toggleButton->property("iconActive").isNull() || m_toggleButton->property("iconActive").toBool() != m_active) {
        m_toggleButton->setIcon(youngLionIcon(m_active ? "media/stop" : "media/play", QColor("#171410")));
        m_toggleButton->setProperty("iconActive", m_active);
    }
    m_toggleButton->setEnabled(m_active || m_startEnabled);
    m_interval->setEnabled(!m_active && m_startEnabled);
    m_recordHistory->setEnabled(!m_active && m_startEnabled);
    m_interfaceSelector->setEnabled(!m_active && m_interfaceSelector->count() > 1);
}
