#include "workspace_page.h"
#include "../widgets/live_topology_view.h"
#include "../widgets/live_device_list_view.h"

#include <QCheckBox>
#include <QComboBox>
#include <QStackedWidget>
#include <QSignalBlocker>
#include <QCoreApplication>
#include <QFrame>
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
    label->setWordWrap(true);
    return label;
}
}

WorkspacePage::WorkspacePage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(14);

    auto *title = new QLabel(trWorkspace("Canlı İzleme"), this);
    title->setObjectName("WorkspaceTitle");
    auto *subtitle = new QLabel(
        trWorkspace("Yerel ağınızdaki cihazları tek bir oturum boyunca izleyin."),
        this);
    subtitle->setObjectName("WorkspaceSubtitle");
    subtitle->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(subtitle);

    auto *controls = new QFrame(this);
    controls->setObjectName("Panel");
    auto *controlsLayout = new QGridLayout(controls);
    controlsLayout->setContentsMargins(16, 14, 16, 14);
    controlsLayout->setHorizontalSpacing(18);
    controlsLayout->setVerticalSpacing(8);

    auto *controlsTitle = new QLabel(trWorkspace("OTURUM KONTROLLERİ"), controls);
    controlsTitle->setObjectName("WorkspaceControlsTitle");
    controlsLayout->addWidget(controlsTitle, 0, 0, 1, 3);

    m_toggleButton = new QPushButton(trWorkspace("Canlı izlemeyi başlat"), controls);
    m_toggleButton->setObjectName("Primary");
    m_toggleButton->setMinimumWidth(190);
    m_toggleButton->setMinimumHeight(38);
    controlsLayout->addWidget(m_toggleButton, 1, 0, 2, 1);

    auto *intervalLabel = makeCaption(trWorkspace("TARAMA ARALIĞI"), controls);
    intervalLabel->setObjectName("WorkspaceIntervalLabel");
    m_interval = new QSpinBox(controls);
    m_interval->setObjectName("WorkspaceInterval");
    m_interval->setRange(1, 300);
    m_interval->setValue(5);
    m_interval->setSuffix(QStringLiteral(" s"));
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    intervalLabel->setBuddy(m_interval);
    controlsLayout->addWidget(intervalLabel, 1, 1);
    controlsLayout->addWidget(m_interval, 2, 1);

    m_recordHistory = new QCheckBox(trWorkspace("Her turu geçmişe kaydet"), controls);
    m_recordHistory->setObjectName("WorkspaceRecordHistory");
    m_recordHistory->setChecked(true);
    m_recordHistory->setToolTip(
        trWorkspace("Etkin olduğunda tamamlanan her tur tarama geçmişine eklenir."));
    controlsLayout->addWidget(m_recordHistory, 1, 2, 2, 1);
    controlsLayout->setColumnStretch(2, 1);
    layout->addWidget(controls);

    auto *session = new QFrame(this);
    session->setObjectName("Panel");
    auto *sessionLayout = new QGridLayout(session);
    sessionLayout->setContentsMargins(16, 12, 16, 12);
    sessionLayout->setHorizontalSpacing(20);
    sessionLayout->setVerticalSpacing(6);

    auto *sessionTitle = new QLabel(trWorkspace("OTURUM DURUMU"), session);
    sessionTitle->setObjectName("WorkspaceSessionTitle");
    sessionLayout->addWidget(sessionTitle, 0, 0, 1, 2);

    auto *statusCaption = makeCaption(trWorkspace("DURUM"), session);
    statusCaption->setObjectName("WorkspaceStatusCaption");
    sessionLayout->addWidget(statusCaption, 1, 0);
    m_status = makeValue(trWorkspace("Canlı izleme kapalı"), session);
    m_status->setObjectName("WorkspaceStatus");
    sessionLayout->addWidget(m_status, 2, 0);

    auto *scopeCaption = makeCaption(trWorkspace("TARAMA KAPSAMI"), session);
    scopeCaption->setObjectName("WorkspaceScopeCaption");
    sessionLayout->addWidget(scopeCaption, 1, 1);
    m_scope = makeValue(trWorkspace("Etkin IPv4 adaptörü bekleniyor"), session);
    m_scope->setObjectName("WorkspaceScope");
    sessionLayout->addWidget(m_scope, 2, 1);

    auto *cyclesCaption = makeCaption(trWorkspace("TAMAMLANAN TUR"), session);
    cyclesCaption->setObjectName("WorkspaceCyclesCaption");
    sessionLayout->addWidget(cyclesCaption, 3, 0);
    m_completedCycles = makeValue(QStringLiteral("0"), session);
    m_completedCycles->setObjectName("WorkspaceCompletedCycles");
    sessionLayout->addWidget(m_completedCycles, 4, 0);

    auto *lastCaption = makeCaption(trWorkspace("SON TAMAMLANMA"), session);
    lastCaption->setObjectName("WorkspaceLastCaption");
    sessionLayout->addWidget(lastCaption, 3, 1);
    m_lastCompleted = makeValue(QStringLiteral("—"), session);
    m_lastCompleted->setObjectName("WorkspaceLastCompleted");
    sessionLayout->addWidget(m_lastCompleted, 4, 1);
    layout->addWidget(session);

    auto *topologyHeader = new QHBoxLayout;
    auto *topologyTitle = new QLabel(trWorkspace("CANLI AĞ TOPOLOJİSİ"), this);
    topologyTitle->setObjectName("WorkspaceTopologyTitle");
    topologyHeader->addWidget(topologyTitle);
    topologyHeader->addStretch();

    m_viewSwitcher = new QComboBox(this);
    m_viewSwitcher->setObjectName("WorkspaceViewSwitcher");
    m_viewSwitcher->addItem(trWorkspace("Topology"), 0);
    m_viewSwitcher->addItem(trWorkspace("Device list"), 1);
    m_viewSwitcher->setAccessibleName(trWorkspace("Live network view"));
    topologyHeader->addWidget(m_viewSwitcher);

    m_topologySummary = new QLabel(trWorkspace("0 devices · 0 reachable · 0 unverified"), this);
    m_topologySummary->setObjectName("MetricHint");
    topologyHeader->addWidget(m_topologySummary);

    m_showUnverified = new QCheckBox(trWorkspace("Doğrulanamayan cihazları göster"), this);
    m_showUnverified->setObjectName("WorkspaceShowUnverified");
    m_showUnverified->setChecked(true);
    topologyHeader->addWidget(m_showUnverified);

    m_animateConnections = new QCheckBox(trWorkspace("Bağlantıları canlandır"), this);
    m_animateConnections->setObjectName("WorkspaceAnimateConnections");
    m_animateConnections->setChecked(QSettings().value("monitor/animateConnections", true).toBool());
    topologyHeader->addWidget(m_animateConnections);

    auto *fitButton = new QPushButton(trWorkspace("Görünüme sığdır"), this);
    fitButton->setObjectName("WorkspaceFitTopology");
    topologyHeader->addWidget(fitButton);
    layout->addLayout(topologyHeader);

    auto *topologyBody = new QHBoxLayout;
    m_viewStack = new QStackedWidget(this);
    m_viewStack->setObjectName("WorkspaceLiveViewStack");
    m_topology = new LiveTopologyView(m_viewStack);
    m_deviceList = new LiveDeviceListView(m_viewStack);
    m_viewStack->addWidget(m_topology);
    m_viewStack->addWidget(m_deviceList);
    topologyBody->addWidget(m_viewStack, 1);

    auto *inspector = new QFrame(this);
    inspector->setObjectName("Panel");
    inspector->setMinimumWidth(190);
    inspector->setMaximumWidth(250);
    auto *inspectorLayout = new QVBoxLayout(inspector);
    inspectorLayout->setContentsMargins(14, 12, 14, 12);
    auto *inspectorTitle = new QLabel(trWorkspace("SEÇİLİ CİHAZ"), inspector);
    inspectorTitle->setObjectName("WorkspaceInspectorTitle");
    inspectorLayout->addWidget(inspectorTitle);
    m_selectedDeviceDetails = new QLabel(
        trWorkspace("Ayrıntılarını görmek için canlı görünümden bir cihaz seçin."), inspector);
    m_selectedDeviceDetails->setObjectName("WorkspaceDeviceDetails");
    m_selectedDeviceDetails->setTextFormat(Qt::PlainText);
    m_selectedDeviceDetails->setWordWrap(true);
    m_selectedDeviceDetails->setTextInteractionFlags(Qt::TextSelectableByMouse);
    inspectorLayout->addWidget(m_selectedDeviceDetails, 1);
    topologyBody->addWidget(inspector);
    layout->addLayout(topologyBody, 1);

    auto *topologyHint = new QLabel(
        trWorkspace("Çizgiler mantıksal izleme ilişkisini gösterir; fiziksel bağlantı kanıtı değildir. "
                    "Tek bir başarısız tarama cihazın çevrimdışı olduğunu kanıtlamaz."),
        this);
    topologyHint->setObjectName("WorkspaceTopologyHint");
    topologyHint->setWordWrap(true);
    layout->addWidget(topologyHint);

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
    fitButton->setVisible(true);
    connect(m_viewSwitcher, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, fitButton](int index) {
        m_viewStack->setCurrentIndex(index);
        fitButton->setVisible(index == 0);
    });
    connect(m_topology, &LiveTopologyView::deviceSelected,
            this, &WorkspacePage::handleTopologySelection);
    connect(m_deviceList, &LiveDeviceListView::deviceSelected,
            this, &WorkspacePage::handleListSelection);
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
    m_scope->setText(scope.isEmpty()
        ? trWorkspace("Etkin IPv4 adaptörü bekleniyor") : scope);

    switch (state) {
    case SessionDisplayState::Stopped:
        m_status->setText(trWorkspace("Canlı izleme kapalı"));
        break;
    case SessionDisplayState::Starting:
        m_status->setText(trWorkspace("Canlı izleme · Başlatılıyor"));
        break;
    case SessionDisplayState::Scanning:
        m_status->setText(trWorkspace("Canlı izleme · Tarama sürüyor"));
        break;
    case SessionDisplayState::Waiting:
        m_status->setText(trWorkspace("Canlı izleme · Sonraki tarama %1 s").arg(remainingSeconds));
        break;
    case SessionDisplayState::Stopping:
        m_status->setText(trWorkspace("Canlı izleme durduruluyor…"));
        break;
    }

    const QString lastText = lastCompletedUtc.isValid()
        ? QLocale().toString(lastCompletedUtc.toLocalTime(), QLocale::ShortFormat)
        : QString();
    setSessionMetrics(completedCycles, lastText);
    updateControls();
}

void WorkspacePage::setSessionMetrics(quint64 completedCycles, const QString &lastCompleted)
{
    m_completedCycles->setText(QString::number(completedCycles));
    m_lastCompleted->setText(lastCompleted.isEmpty() ? QStringLiteral("—") : lastCompleted);
}

void WorkspacePage::setSessionActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    updateControls();
}

void WorkspacePage::retranslate()
{
    const auto setLabel = [this](const char *name, const char *source) {
        if (auto *label = findChild<QLabel *>(QString::fromLatin1(name)))
            label->setText(trWorkspace(source));
    };
    setLabel("WorkspaceTitle", "Canlı İzleme");
    setLabel("WorkspaceSubtitle", "Yerel ağınızdaki cihazları tek bir oturum boyunca izleyin.");
    setLabel("WorkspaceControlsTitle", "OTURUM KONTROLLERİ");
    setLabel("WorkspaceIntervalLabel", "TARAMA ARALIĞI");
    setLabel("WorkspaceSessionTitle", "OTURUM DURUMU");
    setLabel("WorkspaceStatusCaption", "DURUM");
    setLabel("WorkspaceScopeCaption", "TARAMA KAPSAMI");
    setLabel("WorkspaceCyclesCaption", "TAMAMLANAN TUR");
    setLabel("WorkspaceLastCaption", "SON TAMAMLANMA");
    setLabel("WorkspaceTopologyTitle", "CANLI AĞ GÖRÜNÜMÜ");
    setLabel("WorkspaceInspectorTitle", "SEÇİLİ CİHAZ");
    setLabel("WorkspaceTopologyHint",
        "Çizgiler mantıksal izleme ilişkisini gösterir; fiziksel bağlantı kanıtı değildir. "
        "Tek bir başarısız tarama cihazın çevrimdışı olduğunu kanıtlamaz.");
    m_showUnverified->setText(trWorkspace("Doğrulanamayan cihazları göster"));
    m_animateConnections->setText(trWorkspace("Bağlantıları canlandır"));
    if (auto *fit = findChild<QPushButton *>(QStringLiteral("WorkspaceFitTopology")))
        fit->setText(trWorkspace("Görünüme sığdır"));
    m_topology->retranslate();
    m_deviceList->retranslate();
    const QSignalBlocker switcherBlocker(m_viewSwitcher);
    m_viewSwitcher->setItemText(0, trWorkspace("Topology"));
    m_viewSwitcher->setItemText(1, trWorkspace("Device list"));
    m_viewSwitcher->setAccessibleName(trWorkspace("Live network view"));
    setSelectedDeviceDetails(m_selectedDevice ? &*m_selectedDevice : nullptr);
    m_topologySummary->setText(m_topology->summary());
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
    m_topologySummary->setText(m_topology->summary());
}

void WorkspacePage::selectDevice(const QString &ip)
{
    m_selectedDeviceIp = ip;
    const QSignalBlocker topologyBlocker(m_topology);
    const QSignalBlocker listBlocker(m_deviceList);
    m_topology->selectDevice(ip);
    m_deviceList->selectDevice(ip);
    if (m_deviceList->selectedDevice().isEmpty())
        m_selectedDeviceIp.clear();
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
            trWorkspace("Ayrıntılarını görmek için topolojiden bir cihaz seçin."));
        return;
    }
    m_selectedDevice = *device;
    m_selectedDeviceDetails->setProperty("hasDevice", true);
    const auto status = device->reachability == DeviceReachability::Reachable
        ? trWorkspace("Erişilebilir") : trWorkspace("Şu anda doğrulanmadı");
    QStringList lines{device->address.toString(), status};
    if (!device->hostname.isEmpty()) lines.append(device->hostname);
    if (!device->vendor.isEmpty()) lines.append(device->vendor);
    if (!device->macAddress.isEmpty()) lines.append(QStringLiteral("MAC: %1").arg(device->macAddress));
    m_selectedDeviceDetails->setText(lines.join(QLatin1Char('\n')));
}

void WorkspacePage::updateControls()
{
    m_toggleButton->setText(m_active
        ? trWorkspace("Canlı izlemeyi durdur")
        : trWorkspace("Canlı izlemeyi başlat"));
    m_toggleButton->setEnabled(m_active || m_startEnabled);
    m_interval->setEnabled(!m_active && m_startEnabled);
    m_recordHistory->setEnabled(!m_active && m_startEnabled);
}
