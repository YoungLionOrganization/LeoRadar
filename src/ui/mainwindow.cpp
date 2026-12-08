#include "mainwindow.h"
#include "application/scan_controller.h"
#include "application/discovery_service.h"
#include "application/device_inventory_service.h"
#include "application/live_monitoring_controller.h"
#include "shell/navigation_rail.h"
#include "widgets/placeholder_page.h"
#include "widgets/motion.h"
#include "shell/status_footer.h"
#include "shell/network_toolbar.h"
#include "pages/overview_page.h"
#include "pages/scanner_page.h"
#include "pages/devices_page.h"
#include "pages/network_map_page.h"
#include "pages/history_page.h"
#include "pages/workspace_page.h"
#include "network_topology.h"
#include <QStandardPaths>
#include <QDir>
#include <QUuid>
#include <QNetworkInterface>
#include "device_details_widget.h"
#include "theme_manager.h"
#include "language_manager.h"
#include "network_interface_discovery.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QComboBox>
#include <QFrame>
#include <QApplication>
#include <QClipboard>
#include <QSpinBox>
#include <QScrollArea>
#include <QFormLayout>
#include <QSizePolicy>
#include <QTimer>
#include <QCheckBox>
#include <QLocale>
#include <QSettings>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QShortcut>
#include <QKeySequence>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <utility>

MainWindow::MainWindow(QWidget *parent, LanguageManager *languageManager)
    : QMainWindow(parent),
      m_scanController(new ScanController(this)),
      m_discoveryService(new DiscoveryService(this)),
      m_deviceInventory(new DeviceInventoryService(this)),
      m_liveController(new LiveMonitoringController(this))
{
    m_oui.loadLocal();
    setWindowTitle("LeoRadar");
    resize(1280, 820);
    setMinimumSize(900, 600);

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Persistent navigation rail is an independent shell component.
    m_navigation = new NavigationRail(central);
    root->addWidget(m_navigation);

    auto *workspace = new QWidget;
    m_workspaceLayout = new QVBoxLayout(workspace);
    m_workspaceLayout->setContentsMargins(24, 20, 24, 14);
    m_workspaceLayout->setSpacing(16);

    // Global network context and scan actions are owned by NetworkToolbar.
    auto *topbar = new NetworkToolbar(workspace);
    m_networkToolbar = topbar;
    m_interfaceCombo = topbar->interfaceCombo();
    m_refreshButton = topbar->refreshButton();
    m_scanButton = topbar->scanButton();
    m_stopButton = topbar->stopButton();
    m_workspaceLayout->addWidget(topbar);
    connect(m_liveController, &LiveMonitoringController::scanRequested,
            this, &MainWindow::startScan);
    connect(m_liveController, &LiveMonitoringController::cancellationRequested,
            m_scanController, &ScanController::cancel);
    connect(m_liveController, &LiveMonitoringController::stateChanged,
            this, [this] { updateLiveControls(); scheduleWorkspaceTopologyUpdate(); publishDesktopStatus(); });
    connect(m_liveController, &LiveMonitoringController::countdownChanged,
            this, [this] { updateLiveControls(); publishDesktopStatus(); });

    qApp->setProperty("leoradarReduceMotion", QSettings().value("appearance/reduceMotion", false).toBool());
    m_pages = new Motion::Stack;
    m_workspaceLayout->addWidget(m_pages, 1);

    m_overviewPage = new OverviewPage;
    connect(m_overviewPage, &OverviewPage::scanRequested,
            m_scanButton, &QPushButton::click);
    m_pages->addWidget(m_overviewPage);

    // DevicesPage owns inventory presentation; MainWindow retains scan orchestration.
    m_devicesPage = new DevicesPage;
    m_searchEdit = m_devicesPage->searchEdit();
    m_pages->addWidget(m_devicesPage);
    connect(m_devicesPage, &DevicesPage::deviceSelectionChanged, this,
            [this](const QString &ip) {
        QHostAddress address;
        const auto device = address.setAddress(ip) ? m_deviceInventory->find(address)
                                                    : std::optional<Device>{};
        m_devicesPage->setSelectedDevice(device ? &*device : nullptr);
        if (m_mapPage && !ip.isEmpty()) m_mapPage->selectLiveAddress(ip);
        if (m_workspacePage) {
            if (!ip.isEmpty()) {
                m_workspacePage->selectDevice(ip);
                const bool inWorkspaceScope = m_workspacePage->selectedDevice() == ip;
                m_workspacePage->setSelectedDeviceDetails(
                    inWorkspaceScope && device ? &*device : nullptr);
            } else {
                m_workspacePage->setSelectedDeviceDetails(nullptr);
            }
        }
    });

    m_mapPage = new NetworkMapPage;
    m_pages->addWidget(m_mapPage);
    connect(m_mapPage, &NetworkMapPage::scanRequested, m_scanButton, &QPushButton::click);
    connect(m_mapPage, &NetworkMapPage::openDeviceRequested, this, [this](const QString &ip) {
        if (m_devicesPage->selectAddress(ip))
            m_navigation->setCurrentPage(1);
    });
    m_scannerPage = new ScannerPage;
    m_targetEdit = m_scannerPage->targetEdit();
    m_timeoutSpinBox = m_scannerPage->timeoutSpinBox();
    connect(m_scannerPage, &ScannerPage::useAdapterRequested, this, [this] {
        m_targetEdit->setProperty("customTarget", false);
        m_targetEdit->setText(selectedInterfaceCidr());
    });
    connect(m_scannerPage, &ScannerPage::scanRequested,
            m_scanButton, &QPushButton::click);
    connect(m_targetEdit, &QLineEdit::textEdited, this, [this] {
        m_targetEdit->setProperty("customTarget", true);
    });
    connect(m_targetEdit, &QLineEdit::textChanged, this, [this](const QString &target) {
        m_overviewPage->setTargetSummary(target.trimmed().isEmpty()
            ? QCoreApplication::translate("LeoRadar", "Hedef ağ belirtilmedi") : target.trimmed());
        setScanActionsEnabled(!m_stopButton->isEnabled() && !target.trimmed().isEmpty());
        updateLiveControls();
        scheduleWorkspaceTopologyUpdate();
    });
    m_pages->addWidget(m_scannerPage);
    m_historyPage = new HistoryPage;
    m_pages->addWidget(m_historyPage);
    const QString historyPath = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("scan-history.json");
    m_history = std::make_unique<ScanHistory>(historyPath);
    QString historyError;
    if (!m_history->load(historyError)) m_historyPage->setStorageError(historyError);
    m_historyPage->setEntries(m_history->entries());
    m_mapPage->setHistory(m_history->entries());
    m_devicesPage->detailsWidget()->setHistory(m_history->entries());
    connect(m_historyPage, &HistoryPage::removeRequested, this, [this](const QString &id) {
        QString error;
        if (m_history->remove(id,error)) {
            m_historyPage->setEntries(m_history->entries());
            m_mapPage->setHistory(m_history->entries());
            m_devicesPage->detailsWidget()->setHistory(m_history->entries());
        }
        m_historyPage->setStorageError(error);
    });
    connect(m_historyPage, &HistoryPage::clearRequested, this, [this] {
        QString error;
        if (m_history->clear(error)) {
            m_historyPage->setEntries(m_history->entries());
            m_mapPage->setHistory(m_history->entries());
            m_devicesPage->detailsWidget()->setHistory(m_history->entries());
        }
        m_historyPage->setStorageError(error);
    });
    auto *settingsPage = new QWidget;
    settingsPage->setObjectName("SettingsPage");
    auto *settingsPageLayout = new QVBoxLayout(settingsPage);
    settingsPageLayout->setContentsMargins(0, 0, 0, 0);
    settingsPageLayout->setSpacing(12);
    auto *settingsTitle = new QLabel(QCoreApplication::translate("LeoRadar", "Ayarlar"), settingsPage);
    settingsTitle->setObjectName("PageTitle");
    settingsPageLayout->addWidget(settingsTitle);

    // Keep the heading visible while allowing every preference to remain
    // reachable at small window sizes, large font sizes and high DPI.
    auto *settingsScroll = new QScrollArea(settingsPage);
    settingsScroll->setObjectName("SettingsScroll");
    settingsScroll->setFrameShape(QFrame::NoFrame);
    settingsScroll->setWidgetResizable(true);
    settingsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto *settings = new QWidget;
    settings->setObjectName("SettingsContent");
    auto *settingsLayout = new QVBoxLayout(settings);
    settingsLayout->setContentsMargins(0, 2, 8, 4);
    settingsLayout->setSpacing(12);
    settingsScroll->setWidget(settings);
    settingsPageLayout->addWidget(settingsScroll, 1);

    auto *appearance = new QFrame(settings);
    appearance->setObjectName("Panel");
    auto *appearanceLayout = new QFormLayout(appearance);
    appearanceLayout->setContentsMargins(16, 12, 16, 12);
    auto *themeLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Görünüm"), appearance);
    themeLabel->setObjectName("ContextValue");
    auto *themeCombo = new QComboBox(appearance);
    themeCombo->setAccessibleName(themeLabel->text());
    themeLabel->setBuddy(themeCombo);
    for (const auto theme : {ThemeId::DarkGold, ThemeId::LightGold, ThemeId::System})
        themeCombo->addItem(ThemeManager::themeName(theme), static_cast<int>(theme));
    themeCombo->setCurrentIndex(themeCombo->findData(static_cast<int>(ThemeManager::savedTheme())));
    connect(themeCombo, &QComboBox::activated, this, [themeCombo](int index) {
        const auto theme = static_cast<ThemeId>(themeCombo->itemData(index).toInt());
        if (!ThemeManager::apply(*qApp, theme))
            themeCombo->setCurrentIndex(themeCombo->findData(static_cast<int>(ThemeManager::savedTheme())));
    });
    appearanceLayout->setRowWrapPolicy(QFormLayout::WrapLongRows);
    appearanceLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    appearanceLayout->setHorizontalSpacing(20);
    themeCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    appearanceLayout->addRow(themeLabel, themeCombo);
    settingsLayout->addWidget(appearance);
    auto *motionPanel = new QFrame(settings);
    motionPanel->setObjectName("Panel");
    auto *motionLayout = new QVBoxLayout(motionPanel);
    motionLayout->setContentsMargins(16, 12, 16, 12);
    auto *reduceMotion = new QCheckBox(QCoreApplication::translate("LeoRadar", "Hareketi azalt"), motionPanel);
    reduceMotion->setObjectName("ReduceMotion");
    reduceMotion->setChecked(Motion::reduced());
    auto *motionHint = new QLabel(QCoreApplication::translate("LeoRadar", "Sayfa geçişlerini, etkileşim efektlerini ve canlı topoloji animasyonlarını azaltır."), motionPanel);
    motionHint->setObjectName("MetricHint");
    motionHint->setWordWrap(true);
    motionLayout->addWidget(reduceMotion);
    motionLayout->addWidget(motionHint);
    auto *topologySettings=new QPushButton(QCoreApplication::translate("LeoRadar", "Topoloji görselleştirmesi"),motionPanel);
    motionLayout->addWidget(topologySettings, 0, Qt::AlignLeft);
    connect(topologySettings,&QPushButton::clicked,this,[this] { if(m_workspacePage) m_workspacePage->openTopologySettings(); });
    settingsLayout->addWidget(motionPanel);
    connect(reduceMotion, &QCheckBox::toggled, this, [this](bool enabled) {
        qApp->setProperty("leoradarReduceMotion", enabled);
        QSettings().setValue("appearance/reduceMotion", enabled);
        if (enabled) { m_pages->cancelTransition(); Motion::cancel(this); }
        if (m_workspacePage) m_workspacePage->setReducedMotion(enabled);
    });
    auto *language = new QFrame(settings);
    language->setObjectName("Panel");
    auto *languageLayout = new QVBoxLayout(language);
    languageLayout->setContentsMargins(16, 12, 16, 12);
    auto *languageRow = new QFormLayout;
    auto *languageLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Dil"), language);
    languageLabel->setObjectName("ContextValue");
    auto *languageCombo = new QComboBox(language);
    languageCombo->setAccessibleName(languageLabel->text());
    languageLabel->setBuddy(languageCombo);
    languageCombo->addItem(QCoreApplication::translate("LeoRadar", "Sistem dili"), QStringLiteral("system"));
    languageCombo->addItem(QStringLiteral("Türkçe"), QStringLiteral("tr"));
    languageCombo->addItem(QStringLiteral("English"), QStringLiteral("en"));
    languageCombo->addItem(QStringLiteral("Azərbaycan dili"), QStringLiteral("az"));
    languageCombo->addItem(QStringLiteral("Deutsch"), QStringLiteral("de"));
    languageCombo->addItem(QStringLiteral("Русский"), QStringLiteral("ru"));
    languageCombo->setCurrentIndex(languageCombo->findData(LanguageManager::savedLanguage()));
    connect(languageCombo, &QComboBox::activated, this, [this, languageCombo, languageManager](int index) {
        if (languageManager && languageManager->applyPreference(languageCombo->itemData(index).toString())) {
            refreshLanguage();
        } else {
            languageCombo->setCurrentIndex(languageCombo->findData(LanguageManager::savedLanguage()));
        }
    });
    languageRow->setRowWrapPolicy(QFormLayout::WrapLongRows);
    languageRow->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    languageRow->setHorizontalSpacing(20);
    languageCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    languageRow->addRow(languageLabel, languageCombo);
    languageLayout->addLayout(languageRow);
    auto *languageHint = new QLabel(QCoreApplication::translate("LeoRadar",
        "Dil değişikliği anında uygulanır."), language);
    languageHint->setObjectName("MetricHint");
    languageHint->setWordWrap(true);
    languageLayout->addWidget(languageHint);
    settingsLayout->addWidget(language);
    auto *about = new QFrame(settings);
    about->setObjectName("Panel");
    auto *aboutLayout = new QVBoxLayout(about);
    aboutLayout->setContentsMargins(16,12,16,12);
    auto *aboutTitle = new QLabel(QCoreApplication::translate("LeoRadar", "LeoRadar hakkında"),about);
    aboutTitle->setObjectName("Section");
    aboutLayout->addWidget(aboutTitle);
    auto *aboutVersion = new QLabel(QStringLiteral("LeoRadar %1 · GPL-3.0-only · Qt %2")
        .arg(QCoreApplication::applicationVersion(),QString::fromLatin1(qVersion())),about);
    aboutVersion->setTextFormat(Qt::PlainText);
    aboutVersion->setWordWrap(true);
    aboutVersion->setTextInteractionFlags(Qt::TextSelectableByMouse);
    aboutLayout->addWidget(aboutVersion);
    auto *notice = new QLabel(QCoreApplication::translate("LeoRadar",
        "İlk sürüm · Yalnızca izinli ağları tarayın. Fiziksel konum ve topoloji deneysel özelliklerdir."),about);
    notice->setWordWrap(true);
    notice->setObjectName("MetricHint");
    aboutLayout->addWidget(notice);
    auto *project = new QLabel(QStringLiteral("<a href=\"https://github.com/YoungLionOrganization/LeoRadar\">GitHub · LeoRadar</a>"),about);
    project->setOpenExternalLinks(true);
    aboutLayout->addWidget(project);
#ifdef Q_OS_LINUX
    auto *desktopPanel=new QFrame(settings);
    desktopPanel->setObjectName("Panel");
    auto *desktopLayout=new QVBoxLayout(desktopPanel);
    desktopLayout->setContentsMargins(16, 12, 16, 12);
    desktopLayout->setSpacing(8);
    m_desktopSharing=new QCheckBox(QCoreApplication::translate("LeoRadar","Masaüstü widget'larıyla özet paylaş"),desktopPanel);
    m_desktopSharing->setChecked(QSettings().value("widgets/shareSummary",false).toBool());
    desktopLayout->addWidget(m_desktopSharing);
    auto *desktopHint=new QLabel(QCoreApplication::translate("LeoRadar","Yalnızca yerel cihaz sayıları ve izleme durumu paylaşılır. IP, MAC ve cihaz adları paylaşılmaz."),desktopPanel);
    desktopHint->setObjectName("MetricHint");
    desktopHint->setWordWrap(true);
    desktopLayout->addWidget(desktopHint);
    m_desktopShareState=new QLabel(desktopPanel);
    m_desktopShareState->setTextFormat(Qt::PlainText);
    m_desktopShareState->setWordWrap(true);
    desktopLayout->addWidget(m_desktopShareState);
    settingsLayout->addWidget(desktopPanel);
    m_desktopStatus=std::make_unique<DesktopStatus>(DesktopStatus::runtimeDirectory());
    m_desktopTimer=new QTimer(this);
    m_desktopTimer->setInterval(2000);
    connect(m_desktopTimer,&QTimer::timeout,this,&MainWindow::publishDesktopStatus);
    connect(m_desktopSharing,&QCheckBox::toggled,this,[this](bool enabled) {
        QSettings().setValue("widgets/shareSummary",enabled);
        if (enabled) { publishDesktopStatus();m_desktopTimer->start(); }
        else {m_desktopTimer->stop();m_desktopStatus->clear();publishDesktopStatus();}
    });
#endif
    settingsLayout->addWidget(about);
    settingsLayout->addStretch();
    m_pages->addWidget(settingsPage);

    m_workspacePage = new WorkspacePage;
    m_workspacePage->setReducedMotion(Motion::reduced());
    m_workspaceTopologyTimer = new QTimer(this);
    m_workspaceTopologyTimer->setSingleShot(true);
    m_workspaceTopologyTimer->setInterval(80);
    connect(m_workspaceTopologyTimer, &QTimer::timeout,
            this, &MainWindow::updateWorkspaceTopology);
    m_workspacePage->setIntervalSeconds(QSettings().value("monitor/intervalSeconds", 5).toInt());
    m_workspacePage->setRecordHistory(QSettings().value("monitor/saveHistory", true).toBool());
    m_pages->addWidget(m_workspacePage);
    connect(m_workspacePage, &WorkspacePage::startRequested,
            this, &MainWindow::toggleLiveMonitoring);
    connect(m_workspacePage, &WorkspacePage::stopRequested,
            this, &MainWindow::stopLiveMonitoring);
    connect(m_workspacePage, &WorkspacePage::fullscreenToggled,
            this, &MainWindow::setLiveMonitoringFullscreen);
    connect(m_workspacePage, &WorkspacePage::interfaceSelectionChanged, this, [this](int index) {
        if (index >= 0 && index < m_interfaceCombo->count()
            && m_interfaceCombo->currentIndex() != index)
            m_interfaceCombo->setCurrentIndex(index);
    });
    connect(m_workspacePage, &WorkspacePage::deviceSelected, this,
            [this](const QString &ip) {
                if (!ip.isEmpty()) m_devicesPage->selectAddress(ip);
                else m_workspacePage->setSelectedDeviceDetails(nullptr);
            });

    auto *footer = new StatusFooter;
    m_statusFooter = footer;
    m_progress = footer->progressBar();
    m_statusLabel = footer->statusLabel();
    connect(m_devicesPage, &DevicesPage::deviceCopied, this, [this](const QString &ip) {
        QApplication::clipboard()->setText(ip);
        setStatusMessage([] { return QCoreApplication::translate("LeoRadar", "IP adresi panoya kopyalandı."); });
    });
    connect(m_devicesPage, &DevicesPage::statusMessageRequested,
            this, [this](const QString &message) { setStatusMessage([message] { return message; }); });
    m_workspaceLayout->addWidget(footer);
    root->addWidget(workspace, 1);
    setCentralWidget(central);
    Motion::attachFeedback(central);

    connect(m_navigation, &NavigationRail::pageSelected, this, &MainWindow::navigateTo);
    auto *leaveLiveFullscreen = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    leaveLiveFullscreen->setContext(Qt::WindowShortcut);
    connect(leaveLiveFullscreen, &QShortcut::activated, this, [this] {
        if (m_liveMonitoringFullscreen)
            setLiveMonitoringFullscreen(false);
    });
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::detectNetwork);
    auto *refreshShortcut = new QShortcut(QKeySequence::Refresh, this);
    refreshShortcut->setContext(Qt::WindowShortcut);
    connect(refreshShortcut, &QShortcut::activated, this, &MainWindow::detectNetwork);
    auto *searchShortcut = new QShortcut(QKeySequence::Find, this);
    searchShortcut->setContext(Qt::WindowShortcut);
    connect(searchShortcut, &QShortcut::activated, this, [this] { m_searchEdit->setFocus(); });
    auto *scanShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
    scanShortcut->setContext(Qt::WindowShortcut);
    connect(scanShortcut, &QShortcut::activated, m_scanButton, &QPushButton::click);
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::stopScan);
    connect(m_scanController, &ScanController::resultAvailable, this,
            [this](const ScanResult &result) {
        if (m_pendingHistory) addResult(result);
    });
    connect(m_discoveryService, &DiscoveryService::hostnameResolved, this,
            [this](const QString &ip, const QString &hostname) {
        // DNS is identity evidence, never positive liveness evidence.
        const QHostAddress address(ip);
        if (!m_deviceInventory->find(address)) return;
        DeviceObservation observation;
        observation.address = address;
        observation.method = DiscoveryMethod::ReverseDns;
        observation.hostname = hostname;
        addObservation(observation);
    });
    connect(m_deviceInventory, &DeviceInventoryService::deviceUpdated,
            m_devicesPage, &DevicesPage::upsertDevice);
    connect(m_deviceInventory, &DeviceInventoryService::deviceRemoved, this,
            [this](const QHostAddress &address) {
        const QString ip = address.toString();
        m_devicesPage->removeDevice(ip);
        m_mapPage->removeDevice(address);
        if (m_workspacePage && m_workspacePage->selectedDevice() == ip) {
            m_workspacePage->selectDevice({});
            m_workspacePage->setSelectedDeviceDetails(nullptr);
        }
    });
    connect(m_deviceInventory, &DeviceInventoryService::inventoryCleared,
            m_devicesPage, &DevicesPage::clearDevices);
    connect(m_deviceInventory, &DeviceInventoryService::deviceUpdated,
            m_mapPage, &NetworkMapPage::upsertDevice);
    connect(m_deviceInventory, &DeviceInventoryService::inventoryCleared,
            m_mapPage, &NetworkMapPage::clearDevices);
    connect(m_deviceInventory, &DeviceInventoryService::inventoryChanged, this,
            [this](qsizetype) { updateDeviceCount(); scheduleWorkspaceTopologyUpdate(); });
    connect(m_scanController, &ScanController::progressChanged, this,
            [this](quint32 completed, quint32 total) {
        m_progress->setRange(0, static_cast<int>(total));
        m_progress->setValue(static_cast<int>(completed));
        if (m_liveController->isActive()) m_workspacePage->setScanProgress(completed,total);
        setStatusMessage([this, completed, total] {
            return QString(QCoreApplication::translate("LeoRadar", "Tarama sürüyor · %1/%2 hedef kontrol edildi · %3 cihaz bulundu"))
                .arg(completed).arg(total).arg(m_liveCycle?m_liveCycle->size():m_deviceInventory->size());
        });
    });
    connect(m_scanController, &ScanController::scanFinished,
            this, &MainWindow::handleScanFinished);
    connect(m_interfaceCombo, &QComboBox::currentIndexChanged, this, [this] {
        m_workspacePage->setSelectedInterfaceIndex(m_interfaceCombo->currentIndex());
        if (m_interfaceCombo->currentIndex() >= 0) {
            if (m_targetEdit && !m_targetEdit->property("customTarget").toBool())
                m_targetEdit->setText(m_interfaceCombo->currentData().toString());
            const QString interfaceName = m_interfaceCombo->currentText();
            setStatusMessage([interfaceName] { return QCoreApplication::translate("LeoRadar", "Seçili ağ arayüzü: ") + interfaceName; });
            m_overviewPage->setTargetSummary(m_targetEdit
                ? m_targetEdit->text().trimmed() : m_interfaceCombo->currentText());
            scheduleWorkspaceTopologyUpdate();
        }
    });

    detectNetwork();
    updateLiveControls();
    scheduleWorkspaceTopologyUpdate();
    publishDesktopStatus();
    if (m_desktopSharing && m_desktopSharing->isChecked()) m_desktopTimer->start();
}

MainWindow::~MainWindow()
{
    if (m_desktopTimer) m_desktopTimer->stop();
    if (m_workspaceTopologyTimer) m_workspaceTopologyTimer->stop();
    if (m_desktopStatus) m_desktopStatus->clear();
    m_liveController->stop();
    // Stop asynchronous callbacks before derived members are destroyed.
    disconnect(m_scanController,nullptr,this,nullptr);
    disconnect(m_discoveryService,nullptr,this,nullptr);
    m_discoveryService->beginGeneration(++m_scanGeneration);
    m_scanController->cancel();
}

QString MainWindow::selectedInterfaceCidr() const
{
    return m_interfaceCombo->currentData().toString();
}

void MainWindow::navigateTo(int page)
{
    if (page < 0 || page >= m_pages->count())
        return;
    if (m_liveMonitoringFullscreen && page != m_pages->indexOf(m_workspacePage))
        setLiveMonitoringFullscreen(false);

    const bool liveMonitoringPage = page == m_pages->indexOf(m_workspacePage);
    m_pages->switchTo(page);
    m_networkToolbar->setVisible(!liveMonitoringPage);
    m_statusFooter->setVisible(!liveMonitoringPage);
    m_workspaceLayout->setContentsMargins(
        liveMonitoringPage ? 12 : 24,
        liveMonitoringPage ? 10 : 20,
        liveMonitoringPage ? 12 : 24,
        liveMonitoringPage ? 10 : 14);
    m_workspaceLayout->setSpacing(liveMonitoringPage ? 8 : 16);
}

void MainWindow::setLiveMonitoringFullscreen(bool enabled)
{
    if (m_liveMonitoringFullscreen == enabled)
        return;

    if (enabled) {
        m_wasMaximizedBeforeFullscreen = isMaximized();
        m_liveMonitoringFullscreen = true;
        m_navigation->hide();
        m_networkToolbar->hide();
        m_statusFooter->hide();
        m_workspaceLayout->setContentsMargins(0, 0, 0, 0);
        m_workspaceLayout->setSpacing(0);
        m_workspacePage->setFullscreenMode(true);
        showFullScreen();
        return;
    }

    m_liveMonitoringFullscreen = false;
    m_workspacePage->setFullscreenMode(false);
    showNormal();
    if (m_wasMaximizedBeforeFullscreen)
        showMaximized();
    m_navigation->show();
    m_networkToolbar->hide();
    m_statusFooter->hide();
    m_workspaceLayout->setContentsMargins(12, 10, 12, 10);
    m_workspaceLayout->setSpacing(8);
}

void MainWindow::detectNetwork()
{
    if (m_liveController->isActive() || m_pendingHistory || m_scanController->isRunning()) return;
    const QString previousInterface = m_interfaceCombo->currentData(Qt::UserRole + 1).toString();
    m_interfaceCombo->clear();

    const QVector<NetworkInterfaceInfo> interfaces =
        NetworkInterfaceDiscovery::activeIpv4Interfaces();
    for (const NetworkInterfaceInfo &interfaceInfo : interfaces) {
        m_interfaceCombo->addItem(interfaceInfo.displayLabel(), interfaceInfo.cidr());
        m_interfaceCombo->setItemData(m_interfaceCombo->count() - 1,
                                      interfaceInfo.stableId(), Qt::UserRole + 1);
        m_interfaceCombo->setItemData(m_interfaceCombo->count() - 1,
                                      interfaceInfo.interfaceIndex, Qt::UserRole + 2);
    }

    for (int i = 0; i < m_interfaceCombo->count(); ++i) {
        if (m_interfaceCombo->itemData(i, Qt::UserRole + 1).toString() == previousInterface) {
            m_interfaceCombo->setCurrentIndex(i);
            break;
        }
    }

    QStringList interfaceLabels;
    QStringList interfaceCidrs;
    for (int i = 0; i < m_interfaceCombo->count(); ++i) {
        interfaceLabels.append(m_interfaceCombo->itemText(i));
        interfaceCidrs.append(m_interfaceCombo->itemData(i).toString());
    }
    m_workspacePage->setNetworkInterfaces(
        interfaceLabels, interfaceCidrs, m_interfaceCombo->currentIndex());

    const bool hasNetwork = m_interfaceCombo->count() > 0;
    if (m_targetEdit && !m_targetEdit->property("customTarget").toBool()) {
        m_targetEdit->setText(hasNetwork
            ? m_interfaceCombo->currentData().toString() : QString());
    }
    const bool hasTarget = m_targetEdit && !m_targetEdit->text().trimmed().isEmpty();
    setScanActionsEnabled(!m_stopButton->isEnabled() && hasTarget);
    m_overviewPage->setTargetSummary(hasTarget
        ? m_targetEdit->text().trimmed()
        : QCoreApplication::translate("LeoRadar", "Desteklenen adaptör yok"));
    const int interfaceCount = m_interfaceCombo->count();
    setStatusMessage([interfaceCount] {
        return interfaceCount > 0
            ? QString(QCoreApplication::translate("LeoRadar", "%1 desteklenen IPv4 ağ arayüzü bulundu. Tarama için hazır.")).arg(interfaceCount)
            : QCoreApplication::translate("LeoRadar", "Desteklenen aktif IPv4 arayüzü bulunamadı. Şu anda /20–/30 ağları destekleniyor.");
    });
}

void MainWindow::startScan()
{
    const bool liveStart =
        m_liveController->state() == LiveMonitoringController::State::Starting;
    if (m_pendingHistory || m_scanController->isRunning()) {
        if (liveStart)
            m_liveController->scanStartFailed();
        updateLiveControls();
        return;
    }
    // A live session may only launch scans requested by its own scheduler.
    // Manual scans must not overlap a waiting or stopping session.
    if (m_liveController->isActive() && !liveStart)
        return;

    QString targetCidr;
    QString adapterName;
    ScanRequest request;
    bool customTarget = false;

    if (liveStart) {
        // The session owns an immutable request. Do not re-parse editable UI
        // fields here: the user may have changed the scanner page meanwhile.
        request = m_liveController->request();
        targetCidr = QStringLiteral("%1/%2")
            .arg(request.network.toString()).arg(request.prefixLength);
        customTarget = request.interfaceIndex == 0;

        if (request.enforceIcmpBinding) {
            const quint32 firstTarget = request.network.toIPv4Address() + 1u;
            const auto currentRoute = NetworkInterfaceDiscovery::routeIcmpBinding(
                QHostAddress(firstTarget));
            IcmpInterfaceBinding pinnedRoute;
            pinnedRoute.interfaceIndex = request.icmpInterfaceIndex;
            pinnedRoute.interfaceName = request.icmpInterfaceName;
            pinnedRoute.sourceAddress = request.icmpSourceAddress;
            if (!currentRoute
                || !NetworkInterfaceDiscovery::sameRouteBinding(pinnedRoute, *currentRoute)) {
                m_liveController->scanStartFailed();
                setStatusMessage([] {
                    return QCoreApplication::translate(
                        "LeoRadar", "Ağ rotası değişti · Canlı izleme durduruldu. Hedefi ve ağı kontrol edip yeniden başlatın.");
                });
                QMessageBox::warning(this,
                    QCoreApplication::translate("LeoRadar", "Ağ rotası değişti"),
                    QCoreApplication::translate("LeoRadar",
                        "Canlı izleme güvenlik için durduruldu. Ağ rotası değişti. Yeni rotayı kullanmak için hedefi gözden geçirip canlı izlemeyi yeniden başlatın."));
                updateLiveControls();
                return;
            }
            adapterName = request.icmpInterfaceName;
        }

        if (request.interfaceIndex > 0) {
            const auto iface = QNetworkInterface::interfaceFromIndex(request.interfaceIndex);
            bool same = false;
            for (const auto &entry : iface.addressEntries()) {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol
                    && entry.prefixLength() == request.prefixLength
                    && entry.ip().isInSubnet(request.network, request.prefixLength)) {
                    same = true;
                    break;
                }
            }
            if (!same || !iface.flags().testFlag(QNetworkInterface::IsUp)) {
                m_liveController->scanStartFailed();
                setStatusMessage([] {
                    return QCoreApplication::translate(
                        "LeoRadar", "Canlı izleme durdu · Ağ arayüzü değişti.");
                });
                updateLiveControls();
                return;
            }
            adapterName = iface.humanReadableName();
        }
    } else {
        targetCidr = m_targetEdit
            ? m_targetEdit->text().trimmed() : selectedInterfaceCidr();
        if (targetCidr.isEmpty()) {
            QMessageBox::warning(this,
                QCoreApplication::translate("LeoRadar", "Tarama hedefi eksik"),
                QCoreApplication::translate("LeoRadar",
                    "Bir ağ adaptörü seçin veya Tarayıcı bölümüne IPv4 CIDR hedefi girin."));
            return;
        }

        QString error;
        if (!NetworkScanner::parseCidr(targetCidr, request, error)) {
            QMessageBox::warning(this,
                QCoreApplication::translate("LeoRadar", "Geçersiz tarama hedefi"), error);
            return;
        }
        if (m_timeoutSpinBox)
            request.timeoutMs = m_timeoutSpinBox->value();
        request.concurrency = m_scannerPage->concurrency();
        request.readNeighborTable = m_scannerPage->readNeighborTable();
        request.resolveHostnames = m_scannerPage->resolveHostnames();
        request.activeArp = m_scannerPage->activeArp();
        request.localServices = m_scannerPage->localServices();
        customTarget = m_targetEdit
            && m_targetEdit->property("customTarget").toBool();
        // For manual CIDRs, let the neighbor-table reader resolve the actual
        // egress interface per cached target instead of trusting the selected UI adapter.
        request.interfaceIndex = customTarget
            ? 0 : m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();
        if (!customTarget)
            adapterName = m_interfaceCombo->currentText();
    }

    QString error;
    if (!m_scanController->start(request, error)) {
        if (liveStart)
            m_liveController->scanStartFailed();
        QMessageBox::critical(this,
            QCoreApplication::translate("LeoRadar", "Tarama başlatılamadı"), error);
        setStatusMessage([error] {
            return QCoreApplication::translate("LeoRadar", "Tarama başlatılamadı: ") + error;
        });
        updateLiveControls();
        return;
    }

    if (liveStart)
        m_liveController->scanStarted();

    m_pendingHistory.emplace();
    m_pendingHistory->id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_pendingHistory->startedUtc = QDateTime::currentDateTimeUtc();
    m_pendingHistory->request = request;
    m_pendingHistory->target = QStringLiteral("%1/%2")
        .arg(request.network.toString()).arg(request.prefixLength);
    m_pendingHistory->adapter = adapterName;
    m_scanTimer.start();
    ++m_scanGeneration;
    m_discoveryService->beginGeneration(m_scanGeneration);
    if (!m_liveController->isActive() || m_liveController->isFirstCycle())
        m_deviceInventory->clear();
    if (m_liveController->isActive()) {
        m_liveCycle.emplace();
        m_liveCycle->setPreviousInventory(m_deviceInventory->snapshot());
    }
    QSet<QString> localAddresses;
    for (const auto &address : QNetworkInterface::allAddresses()) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol
            && address.isInSubnet(request.network, request.prefixLength)) {
            localAddresses.insert(address.toString());
        }
    }
    if (!m_liveController->isActive() || m_liveController->isFirstCycle()) {
        m_mapPage->setScope(request.network, request.prefixLength,
                            localAddresses, request.interfaceIndex);
    }
    if (m_liveController->isActive())
        m_liveController->markFirstCycleStarted();
    m_overviewPage->resetOpenPorts();
    setStatusMessage([targetCidr] {
        return QCoreApplication::translate("LeoRadar", "Ağ taranıyor: ") + targetCidr;
    });
    m_progress->setRange(0, 0);
    m_progress->show();
    setScanning(true);

    if (!m_liveController->isActive() && m_navigation->currentPage() != 2)
        m_navigation->setCurrentPage(1);
    updateLiveControls();
}

void MainWindow::stopScan()
{
    if (m_liveController->isActive()) { stopLiveMonitoring(); return; }
    m_scanController->cancel();
    m_stopButton->setEnabled(false);
    setStatusMessage([] { return QCoreApplication::translate("LeoRadar", "Tarama durduruluyor…"); });
}

void MainWindow::handleScanFinished(const ScanReport &report)
{
    for (const ScanResult &result : report.results) {
        QHostAddress address;
        if (address.setAddress(result.ip) && (m_liveCycle ? !m_liveCycle->find(address) : !m_deviceInventory->find(address).has_value()))
            addResult(result);
    }

    for (const DeviceObservation &observation : report.neighborObservations)
        addObservation(observation);

    const bool liveCycle=m_liveCycle.has_value();
    if (liveCycle) {
        // Keep this generation alive during the waiting interval so delayed DNS
        // can enrich identity without changing reachability. The next round
        // advances the generation before starting new work.
        const QVector<Device> previousInventory = m_deviceInventory->snapshot();
        for (const QHostAddress &address :
             m_liveCycle->movedAddresses(previousInventory, report)) {
            m_deviceInventory->removeDevice(address);
        }
        m_deviceInventory->publishDevices(
            m_liveCycle->missed(previousInventory, report));
    }
    const int count = static_cast<int>(liveCycle?m_liveCycle->size():m_deviceInventory->size());
    setStatusMessage([count, completed = report.completedTargets, total = report.totalTargets,
                      error = report.error, cancelled = report.cancelled,
                      neighborError = report.neighborError,
                      providerStatuses = report.providerStatuses] {
        const QString progress = QString(QCoreApplication::translate("LeoRadar", "%1/%2 hedef kontrol edildi"))
            .arg(completed).arg(total);
        QString message;
        if (!error.isEmpty())
            message = count > 0
                ? QString(QCoreApplication::translate("LeoRadar", "Tarama kısmen tamamlandı · %1 cihaz bulundu · %2. %3")).arg(count).arg(progress, error)
                : QString(QCoreApplication::translate("LeoRadar", "Tarama başarısız · %1. %2")).arg(progress, error);
        else if (cancelled)
            message = QCoreApplication::translate("LeoRadar", "Tarama kullanıcı tarafından durduruldu · ") + progress + ".";
        else
            message = count == 0
                ? QString(QCoreApplication::translate("LeoRadar", "Tarama tamamlandı · %1. Yanıt veren cihaz bulunamadı; güvenlik duvarları ICMP yanıtlarını engelliyor olabilir.")).arg(progress)
                : QString(QCoreApplication::translate("LeoRadar", "Tarama tamamlandı · %1 yanıt veren cihaz bulundu · %2.")).arg(count).arg(progress);
        QStringList degradedProviders;
        for (auto it=providerStatuses.cbegin();it!=providerStatuses.cend();++it) {
            if (it->state!=DiscoveryProviderState::Degraded
                && it->state!=DiscoveryProviderState::Failed)
                continue;
            QString detail=discoveryProviderName(it.key())+QStringLiteral(": ")
                +discoveryProviderStateName(it->state);
            if (!it->error.isEmpty())
                detail+=QStringLiteral(" (")+it->error+QLatin1Char(')');
            degradedProviders.append(detail);
        }
        if (!degradedProviders.isEmpty()) {
            message+=QStringLiteral(" ")+QString(
                QCoreApplication::translate("LeoRadar","Keşif kapsamı kısmi: %1"))
                .arg(degradedProviders.join(QStringLiteral(" · ")));
        }
        if (!neighborError.isEmpty())
            message += QCoreApplication::translate("LeoRadar", " Keşif sağlayıcısı uyarısı: ") + neighborError;
        return message;
    });
    if (m_pendingHistory) {
        m_pendingHistory->durationMs = m_scanTimer.elapsed();
        m_pendingHistory->report = report;
        // Persist the exact number of queued/active reverse lookups at the
        // snapshot boundary; later DNS callbacks may enrich live inventory,
        // but must never silently rewrite this historical snapshot.
        if (m_pendingHistory->request.resolveHostnames) {
            m_pendingHistory->pendingDnsLookupsAtSave =
                m_discoveryService->pendingLookupCount();
        }
        m_pendingHistory->devices = m_deviceInventory->snapshot();
        QString error;
        if ((!liveCycle || m_liveController->recordHistory()) && m_history->append(*m_pendingHistory,error)) {
            m_historyPage->setEntries(m_history->entries());
            m_mapPage->setHistory(m_history->entries());
            m_devicesPage->detailsWidget()->setHistory(m_history->entries());
        }
        if (!liveCycle || m_liveController->recordHistory()) m_historyPage->setStorageError(error);
        m_pendingHistory.reset();
    }
    m_liveCycle.reset();
    m_progress->hide();
    if (liveCycle)
        m_liveController->scanFinished(report);
    setScanning(false);
    updateLiveControls();
}

void MainWindow::addResult(const ScanResult &result, DiscoveryMethod method)
{
    QHostAddress address;
    if (!address.setAddress(result.ip)
        || address.protocol() != QAbstractSocket::IPv4Protocol)
        return;

    DeviceObservation observation;
    observation.address = address;
    observation.method = method;
    observation.hostname = result.hostname;
    observation.latencyMs = result.latencyMs;
    observation.reachable = result.status == "Çevrimiçi";
    observation.observedUtc = result.observedUtc;
    addObservation(observation);
}

void MainWindow::addObservation(const DeviceObservation &observation)
{
    const QHostAddress address = observation.address;
    if (address.protocol() != QAbstractSocket::IPv4Protocol)
        return;

    QString error;
    auto enriched=observation;
    if (enriched.vendor.trimmed().isEmpty() && !enriched.macAddress.isEmpty())
        enriched.vendor=m_oui.lookup(enriched.macAddress);
    if (m_liveCycle) {
        if (!m_liveCycle->observe(enriched,QDateTime::currentDateTimeUtc(),error)) return;
        m_deviceInventory->publishDevice(*m_liveCycle->find(address));
    } else if (!m_deviceInventory->mergeObservation(enriched, error)) return;

    // Include ARP-only observations, not just hosts that answered ICMP.
    // DiscoveryService deduplicates addresses and bounds concurrent lookups.
    if (m_pendingHistory && m_pendingHistory->request.resolveHostnames
        && observation.method != DiscoveryMethod::ReverseDns) {
        const auto device = m_deviceInventory->find(address);
        if (device && device->hostname.isEmpty())
            m_discoveryService->requestReverseLookup(address.toString(), m_scanGeneration);
    }
}

void MainWindow::updateDeviceCount()
{
    updateDeviceMetrics();
    m_devicesPage->updateCount();
}

void MainWindow::updateDeviceMetrics()
{
    const QVector<Device> devices = m_deviceInventory->snapshot();
    int online = 0;
    int unknown = 0;
    for (const Device &device : devices) {
        if (device.reachability == DeviceReachability::Reachable)
            ++online;
        else
            ++unknown;
    }

    m_overviewPage->setDeviceMetrics(devices.size(), online, unknown);
}


void MainWindow::setScanning(bool scanning)
{
    const bool canScan = m_targetEdit
        ? !m_targetEdit->text().trimmed().isEmpty()
        : (m_interfaceCombo && m_interfaceCombo->count() > 0);
    const bool locked=scanning || m_liveController->isActive() || m_pendingHistory.has_value();
    setScanActionsEnabled(!locked && canScan);
    m_scanButton->setText(scanning ? QCoreApplication::translate("LeoRadar", "Tarama sürüyor…") : QCoreApplication::translate("LeoRadar", "Taramayı başlat"));
    m_stopButton->setEnabled(scanning || m_liveController->isActive());
    m_interfaceCombo->setEnabled(!locked);
    m_refreshButton->setEnabled(!locked);
    if (m_targetEdit)
        m_targetEdit->setEnabled(!locked);
    if (m_timeoutSpinBox)
        m_timeoutSpinBox->setEnabled(!locked);
    m_scannerPage->setConfigurationEnabled(!locked);
    m_mapPage->setScanning(scanning);
    updateLiveControls();
}

void MainWindow::setScanActionsEnabled(bool enabled)
{
    enabled=enabled && !m_liveController->isActive() && !m_pendingHistory;
    m_scanButton->setEnabled(enabled);
    m_overviewPage->setScanEnabled(enabled);
    m_scannerPage->setScanEnabled(enabled);
    m_mapPage->setScanEnabled(enabled);
}

void MainWindow::setStatusMessage(std::function<QString()> formatter)
{
    m_statusFormatter = std::move(formatter);
    m_statusLabel->setText(m_statusFormatter());
}

void MainWindow::refreshLanguage()
{
    m_devicesPage->retranslateDynamic();
    m_mapPage->retranslate();
    m_historyPage->retranslate();
    m_workspacePage->retranslate();
    scheduleWorkspaceTopologyUpdate();
    QHostAddress address;
    const auto device = address.setAddress(m_devicesPage->detailsWidget()->ipAddress())
        ? m_deviceInventory->find(address) : std::optional<Device>{};
    m_devicesPage->setSelectedDevice(device ? &*device : nullptr);
    m_scanButton->setText(m_scanController->isRunning()
        ? QCoreApplication::translate("LeoRadar", "Tarama sürüyor…")
        : QCoreApplication::translate("LeoRadar", "Taramayı başlat"));
    if (m_targetEdit->text().trimmed().isEmpty())
        m_overviewPage->setTargetSummary(QCoreApplication::translate("LeoRadar", "Hedef ağ belirtilmedi"));
    if (m_statusFormatter)
        m_statusLabel->setText(m_statusFormatter());
    updateLiveControls();
}

void MainWindow::toggleLiveMonitoring()
{
    if (m_liveController->isActive()) { stopLiveMonitoring(); return; }
    if (m_pendingHistory || m_scanController->isRunning()
        || !m_targetEdit || m_targetEdit->text().trimmed().isEmpty()) return;

    QString error;
    ScanRequest request;
    const QString target = m_targetEdit->text().trimmed();
    if (!NetworkScanner::parseCidr(target, request, error)) {
        QMessageBox::warning(this, QCoreApplication::translate("LeoRadar", "Geçersiz tarama hedefi"), error);
        return;
    }
    if (m_timeoutSpinBox) request.timeoutMs = m_timeoutSpinBox->value();
    request.concurrency = m_scannerPage->concurrency();
    request.readNeighborTable = m_scannerPage->readNeighborTable();
    request.resolveHostnames = m_scannerPage->resolveHostnames();
    request.activeArp = m_scannerPage->activeArp();
    request.localServices = m_scannerPage->localServices();
    const bool customTarget = m_targetEdit->property("customTarget").toBool();
    request.interfaceIndex = customTarget ? 0 : m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();

    if (customTarget) {
        const quint32 firstTarget = request.network.toIPv4Address() + 1u;
        const auto route = NetworkInterfaceDiscovery::routeIcmpBinding(
            QHostAddress(firstTarget));
        if (!route || route->interfaceIndex <= 0
            || route->interfaceName.isEmpty() || route->sourceAddress.isNull()) {
            QMessageBox::warning(this,
                QCoreApplication::translate("LeoRadar", "Canlı izleme başlatılamadı"),
                QCoreApplication::translate("LeoRadar",
                    "Özel CIDR hedefi için kullanılabilir bir çıkış rotası belirlenemedi. Ağ bağlantınızı kontrol edin."));
            return;
        }
        request.enforceIcmpBinding = true;
        request.icmpInterfaceIndex = route->interfaceIndex;
        request.icmpInterfaceName = route->interfaceName;
        request.icmpSourceAddress = route->sourceAddress;
    }

    if (!m_liveController->start(request, m_workspacePage->intervalSeconds(),
                                 m_workspacePage->recordHistory(), error)) {
        QMessageBox::warning(this, QCoreApplication::translate("LeoRadar", "Canlı izleme başlatılamadı"), error);
        return;
    }
    QSettings().setValue("monitor/intervalSeconds", m_workspacePage->intervalSeconds());
    QSettings().setValue("monitor/saveHistory", m_liveController->recordHistory());
}

void MainWindow::stopLiveMonitoring()
{
    m_liveController->stop();
    if (!m_pendingHistory)
        setStatusMessage([] { return QCoreApplication::translate("LeoRadar", "Canlı izleme durduruldu."); });
    setScanning(m_pendingHistory.has_value());
    updateLiveControls();
}

void MainWindow::updateLiveControls()
{
    if (!m_workspacePage || !m_liveController) return;

    const bool busy = m_pendingHistory.has_value()
        || (m_scanController && m_scanController->isRunning());
    const bool active = m_liveController->isActive();
    const bool hasTarget = m_targetEdit && !m_targetEdit->text().trimmed().isEmpty();

    WorkspacePage::SessionDisplayState displayState = WorkspacePage::SessionDisplayState::Stopped;
    switch (m_liveController->state()) {
    case LiveMonitoringController::State::Stopped:
        displayState = WorkspacePage::SessionDisplayState::Stopped;
        break;
    case LiveMonitoringController::State::Starting:
        displayState = WorkspacePage::SessionDisplayState::Starting;
        break;
    case LiveMonitoringController::State::Scanning:
        displayState = WorkspacePage::SessionDisplayState::Scanning;
        break;
    case LiveMonitoringController::State::Waiting:
        displayState = WorkspacePage::SessionDisplayState::Waiting;
        break;
    case LiveMonitoringController::State::Stopping:
        displayState = WorkspacePage::SessionDisplayState::Stopping;
        break;
    }

    QString scopeLabel;
    if (hasTarget) {
        ScanRequest scopeRequest;
        bool parsed = false;
        if (active) {
            scopeRequest = m_liveController->request();
            parsed = true;
        } else {
            QString error;
            parsed = NetworkScanner::parseCidr(m_targetEdit->text().trimmed(),
                                                scopeRequest, error);
            if (parsed && !m_targetEdit->property("customTarget").toBool())
                scopeRequest.interfaceIndex =
                    m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();
        }
        if (parsed) {
            scopeLabel = QStringLiteral("%1/%2")
                .arg(scopeRequest.network.toString())
                .arg(scopeRequest.prefixLength);
            if (scopeRequest.interfaceIndex > 0) {
                const auto interface = QNetworkInterface::interfaceFromIndex(
                    scopeRequest.interfaceIndex);
                if (interface.isValid() && !interface.humanReadableName().isEmpty())
                    scopeLabel += QStringLiteral(" · ") + interface.humanReadableName();
            }
        }
    }

    m_workspacePage->setSessionState(
        displayState, active, !busy && hasTarget, scopeLabel,
        m_liveController->remainingSeconds(),
        m_liveController->completedCycles(),
        m_liveController->lastCompletedUtc());
}

void MainWindow::scheduleWorkspaceTopologyUpdate()
{
    if (m_workspaceTopologyTimer)
        m_workspaceTopologyTimer->start();
}

void MainWindow::updateWorkspaceTopology()
{
    if (!m_workspacePage || !m_deviceInventory || !m_liveController) return;

    ScanRequest request;
    bool validScope = false;
    if (m_liveController->isActive()) {
        request = m_liveController->request();
        validScope = true;
    } else if (m_targetEdit && !m_targetEdit->text().trimmed().isEmpty()) {
        QString error;
        validScope = NetworkScanner::parseCidr(m_targetEdit->text().trimmed(), request, error);
        if (validScope && !m_targetEdit->property("customTarget").toBool())
            request.interfaceIndex = m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();
        else if (validScope)
            request.interfaceIndex = 0;
    }

    const QVector<TopologyRoute> routes = NetworkTopology::defaultRoutes();
    m_workspacePage->setTopologySnapshot(
        m_deviceInventory->snapshot(),
        validScope ? request.network : QHostAddress(),
        validScope ? request.prefixLength : -1,
        validScope ? request.interfaceIndex : 0,
        routes,
        m_liveController->isActive());
    const auto selected = m_workspacePage->selectedDevice();
    QHostAddress selectedAddress;
    const auto device = selectedAddress.setAddress(selected)
        ? m_deviceInventory->find(selectedAddress) : std::optional<Device>{};
    m_workspacePage->setSelectedDeviceDetails(device ? &*device : nullptr);
}

void MainWindow::publishDesktopStatus()
{
    if (!m_desktopStatus || !m_desktopSharing || !m_desktopShareState) return;
    const auto tr=[](const char *text){return QCoreApplication::translate("LeoRadar",text);};
    if (!m_desktopSharing->isChecked()) {m_desktopShareState->setText(tr("Widget paylaşımı kapalı"));return;}
    const bool scanning=m_pendingHistory.has_value();
    const int next = m_liveController->isActive() && !scanning
        && m_liveController->state() == LiveMonitoringController::State::Waiting
        ? m_liveController->remainingSeconds() : -1;
    const bool published=m_desktopStatus->publish(m_deviceInventory->snapshot(),m_liveController->isActive(),scanning,
        m_liveController->completedCycles(),m_liveController->lastCompletedUtc(),next);
    m_desktopShareState->setText(published?tr("Widget özeti güncel"):tr("Widget özeti yazılamadı · Oturum dizinini veya diğer LeoRadar örneğini kontrol edin."));
}
