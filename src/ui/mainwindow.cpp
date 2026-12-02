#include "mainwindow.h"
#include "shell/navigation_rail.h"
#include "widgets/placeholder_page.h"
#include "shell/status_footer.h"
#include "shell/network_toolbar.h"
#include "pages/overview_page.h"
#include "pages/scanner_page.h"
#include "pages/devices_page.h"
#include "theme_manager.h"
#include "language_manager.h"
#include "neighbor_table.h"
#include "network_interface_discovery.h"

#include <QAbstractSocket>
#include <QComboBox>
#include <QFrame>
#include <QApplication>
#include <QClipboard>
#include <QSpinBox>
#include <QHostInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMetaObject>
#include <QProgressBar>
#include <QShortcut>
#include <QKeySequence>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_watcher(new QFutureWatcher<ScanReport>(this))
{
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
    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(24, 20, 24, 14);
    workspaceLayout->setSpacing(16);

    // Global network context and scan actions are owned by NetworkToolbar.
    auto *topbar = new NetworkToolbar(workspace);
    m_interfaceCombo = topbar->interfaceCombo();
    m_refreshButton = topbar->refreshButton();
    m_scanButton = topbar->scanButton();
    m_stopButton = topbar->stopButton();
    workspaceLayout->addWidget(topbar);

    m_pages = new QStackedWidget;
    workspaceLayout->addWidget(m_pages, 1);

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
        m_devicesPage->setSelectedDevice(
            address.setAddress(ip) ? m_deviceRegistry.find(address) : nullptr);
    });

    m_pages->addWidget(createPlaceholderPage(QCoreApplication::translate("LeoRadar", "Ağ Haritası"),
        QCoreApplication::translate("LeoRadar", "Cihaz topolojisi, gerçek keşif verisi ve doğrulanmış gateway bilgisi hazır olduğunda eklenecek.")));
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
    });
    m_pages->addWidget(m_scannerPage);
    m_pages->addWidget(createPlaceholderPage(QCoreApplication::translate("LeoRadar", "Geçmiş"),
        QCoreApplication::translate("LeoRadar", "Tarama geçmişi, yerel kayıt altyapısı ve sonuçları yeniden açma desteği tamamlandığında etkinleştirilecek.")));
    auto *settings = new QWidget;
    auto *settingsLayout = new QVBoxLayout(settings);
    settingsLayout->setContentsMargins(4, 8, 4, 8);
    settingsLayout->setSpacing(14);
    auto *settingsTitle = new QLabel(QCoreApplication::translate("LeoRadar", "Ayarlar"), settings);
    settingsTitle->setObjectName("PageTitle");
    settingsLayout->addWidget(settingsTitle);

    auto *appearance = new QFrame(settings);
    appearance->setObjectName("Panel");
    auto *appearanceLayout = new QHBoxLayout(appearance);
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
    appearanceLayout->addWidget(themeLabel);
    appearanceLayout->addStretch();
    appearanceLayout->addWidget(themeCombo);
    settingsLayout->addWidget(appearance);
    auto *language = new QFrame(settings);
    language->setObjectName("Panel");
    auto *languageLayout = new QVBoxLayout(language);
    languageLayout->setContentsMargins(16, 12, 16, 12);
    auto *languageRow = new QHBoxLayout;
    auto *languageLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Dil"), language);
    languageLabel->setObjectName("ContextValue");
    auto *languageCombo = new QComboBox(language);
    languageCombo->setAccessibleName(languageLabel->text());
    languageLabel->setBuddy(languageCombo);
    languageCombo->addItem(QCoreApplication::translate("LeoRadar", "Sistem dili"), QStringLiteral("system"));
    languageCombo->addItem(QStringLiteral("Türkçe"), QStringLiteral("tr"));
    languageCombo->addItem(QStringLiteral("English"), QStringLiteral("en"));
    languageCombo->addItem(QStringLiteral("Azərbaycan dili"), QStringLiteral("az"));
    languageCombo->setCurrentIndex(languageCombo->findData(LanguageManager::savedLanguage()));
    connect(languageCombo, &QComboBox::activated, this, [languageCombo](int index) {
        LanguageManager::saveLanguage(languageCombo->itemData(index).toString());
    });
    languageRow->addWidget(languageLabel);
    languageRow->addStretch();
    languageRow->addWidget(languageCombo);
    languageLayout->addLayout(languageRow);
    auto *languageHint = new QLabel(QCoreApplication::translate("LeoRadar",
        "Dil değişikliği uygulama yeniden başlatıldığında etkinleşir."), language);
    languageHint->setObjectName("MetricHint");
    languageHint->setWordWrap(true);
    languageLayout->addWidget(languageHint);
    settingsLayout->addWidget(language);
    settingsLayout->addStretch();
    m_pages->addWidget(settings);

    auto *footer = new StatusFooter;
    m_progress = footer->progressBar();
    m_statusLabel = footer->statusLabel();
    connect(m_devicesPage, &DevicesPage::deviceCopied, this, [this](const QString &ip) {
        QApplication::clipboard()->setText(ip);
        m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "IP adresi panoya kopyalandı."));
    });
    connect(m_devicesPage, &DevicesPage::statusMessageRequested,
            m_statusLabel, &QLabel::setText);
    workspaceLayout->addWidget(footer);
    root->addWidget(workspace, 1);
    setCentralWidget(central);

    connect(m_navigation, &NavigationRail::pageSelected, this, &MainWindow::navigateTo);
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
    connect(m_watcher, &QFutureWatcher<ScanReport>::finished,
            this, &MainWindow::handleScanFinished);
    connect(m_interfaceCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (m_interfaceCombo->currentIndex() >= 0) {
            if (m_targetEdit && !m_targetEdit->property("customTarget").toBool())
                m_targetEdit->setText(m_interfaceCombo->currentData().toString());
            m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "Seçili ağ arayüzü: ") + m_interfaceCombo->currentText());
            m_overviewPage->setTargetSummary(m_targetEdit
                ? m_targetEdit->text().trimmed() : m_interfaceCombo->currentText());
        }
    });

    detectNetwork();
}

MainWindow::~MainWindow()
{
    m_cancelRequested = true;
    if (m_watcher->isRunning())
        m_watcher->waitForFinished();
}

QString MainWindow::selectedInterfaceCidr() const
{
    return m_interfaceCombo->currentData().toString();
}

void MainWindow::navigateTo(int page)
{
    if (page >= 0 && page < m_pages->count())
        m_pages->setCurrentIndex(page);
}

void MainWindow::detectNetwork()
{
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
    m_statusLabel->setText(hasNetwork
        ? QString(QCoreApplication::translate("LeoRadar", "%1 desteklenen IPv4 ağ arayüzü bulundu. Tarama için hazır."))
              .arg(m_interfaceCombo->count())
        : QCoreApplication::translate("LeoRadar", "Desteklenen aktif IPv4 arayüzü bulunamadı. Şu anda /20–/30 ağları destekleniyor."));
}

void MainWindow::startScan()
{
    const QString targetCidr = m_targetEdit
        ? m_targetEdit->text().trimmed() : selectedInterfaceCidr();
    if (targetCidr.isEmpty()) {
        QMessageBox::warning(this, QCoreApplication::translate("LeoRadar", "Tarama hedefi eksik"),
                             QCoreApplication::translate("LeoRadar", "Bir ağ adaptörü seçin veya Tarayıcı bölümüne IPv4 CIDR hedefi girin."));
        return;
    }

    QString error;
    ScanRequest request;
    if (!NetworkScanner::parseCidr(targetCidr, request, error)) {
        QMessageBox::warning(this, QCoreApplication::translate("LeoRadar", "Geçersiz tarama hedefi"), error);
        return;
    }
    if (m_timeoutSpinBox)
        request.timeoutMs = m_timeoutSpinBox->value();
    request.interfaceIndex = m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();
    if (!NetworkScanner::validateRequest(request, error)) {
        QMessageBox::warning(this, QCoreApplication::translate("LeoRadar", "Geçersiz tarama ayarı"), error);
        return;
    }

    if (!NetworkScanner::validateEnvironment(error)) {
        QMessageBox::critical(this, QCoreApplication::translate("LeoRadar", "Tarama bileşeni bulunamadı"), error);
        m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "Tarama başlatılamadı: ping komutu bulunamadı."));
        return;
    }

    m_deviceRegistry.clear();
    m_devicesPage->clearDevices();
    updateDeviceCount();
    m_overviewPage->resetOpenPorts();
    m_cancelRequested = false;
    const quint64 scanGeneration = ++m_scanGeneration;
    m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "Ağ taranıyor: ") + targetCidr);
    m_progress->setRange(0, 0);
    m_progress->show();
    setScanning(true);

    m_watcher->setFuture(QtConcurrent::run([this, request, scanGeneration] {
        ScanReport report = NetworkScanner::scan(
            request,
            [this] { return m_cancelRequested.load(); },
            [this, scanGeneration](const ScanResult &result) {
                QMetaObject::invokeMethod(this, [this, result, scanGeneration] {
                    if (scanGeneration != m_scanGeneration)
                        return;
                    addResult(result);
                    updateDeviceCount();

                    const QString ip = result.ip;
                    QHostInfo::lookupHost(ip, this, [this, ip, scanGeneration](const QHostInfo &info) {
                        if (scanGeneration != m_scanGeneration
                            || info.error() != QHostInfo::NoError
                            || info.hostName() == ip)
                            return;
                        addResult({ip, info.hostName(), "Çevrimiçi"},
                                  DiscoveryMethod::ReverseDns);
                    });
                }, Qt::QueuedConnection);
            },
            {},
            [this, scanGeneration](quint32 completed, quint32 total) {
                QMetaObject::invokeMethod(this, [this, scanGeneration, completed, total] {
                    if (scanGeneration != m_scanGeneration || m_cancelRequested.load())
                        return;
                    m_progress->setRange(0, static_cast<int>(total));
                    m_progress->setValue(static_cast<int>(completed));
                    m_statusLabel->setText(
                        QString(QCoreApplication::translate("LeoRadar", "Tarama sürüyor · %1/%2 hedef kontrol edildi · %3 cihaz bulundu"))
                            .arg(completed).arg(total).arg(m_deviceRegistry.size()));
                }, Qt::QueuedConnection);
            });
        if (!report.cancelled && report.error.isEmpty()) {
            const NeighborTableReport neighbors = NeighborTableReader::read(request);
            report.neighborObservations = neighbors.observations;
            report.neighborError = neighbors.error;
        }
        return report;
    }));
    m_navigation->setCurrentPage(1);
}

void MainWindow::stopScan()
{
    m_cancelRequested = true;
    m_stopButton->setEnabled(false);
    m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "Tarama durduruluyor…"));
}

void MainWindow::handleScanFinished()
{
    const ScanReport report = m_watcher->result();
    for (const ScanResult &result : report.results) {
        QHostAddress address;
        if (address.setAddress(result.ip) && !m_deviceRegistry.find(address))
            addResult(result);
    }

    for (const DeviceObservation &observation : report.neighborObservations)
        addObservation(observation);

    const int count = static_cast<int>(m_deviceRegistry.size());
    updateDeviceCount();
    const QString progressSummary = QString(QCoreApplication::translate("LeoRadar", "%1/%2 hedef kontrol edildi"))
        .arg(report.completedTargets).arg(report.totalTargets);

    if (!report.error.isEmpty()) {
        m_statusLabel->setText(count > 0
            ? QString(QCoreApplication::translate("LeoRadar", "Tarama kısmen tamamlandı · %1 cihaz bulundu · %2. %3"))
                  .arg(count).arg(progressSummary, report.error)
            : QString(QCoreApplication::translate("LeoRadar", "Tarama başarısız · %1. %2")).arg(progressSummary, report.error));
    } else if (m_cancelRequested || report.cancelled) {
        m_statusLabel->setText(QCoreApplication::translate("LeoRadar", "Tarama kullanıcı tarafından durduruldu · ") + progressSummary + ".");
    } else {
        m_statusLabel->setText(count == 0
            ? QString(QCoreApplication::translate("LeoRadar", "Tarama tamamlandı · %1. Yanıt veren cihaz bulunamadı; güvenlik duvarları ICMP yanıtlarını engelliyor olabilir."))
                  .arg(progressSummary)
            : QString(QCoreApplication::translate("LeoRadar", "Tarama tamamlandı · %1 yanıt veren cihaz bulundu · %2."))
                  .arg(count).arg(progressSummary));
    }
    if (!report.neighborError.isEmpty())
        m_statusLabel->setText(m_statusLabel->text() + QCoreApplication::translate("LeoRadar", " MAC bilgisi alınamadı: ") + report.neighborError);
    m_progress->hide();
    setScanning(false);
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
    addObservation(observation);
}

void MainWindow::addObservation(const DeviceObservation &observation)
{
    const QHostAddress address = observation.address;
    if (address.protocol() != QAbstractSocket::IPv4Protocol)
        return;

    QString error;
    if (!m_deviceRegistry.merge(observation, error))
        return;

    const Device *device = m_deviceRegistry.find(address);
    if (!device)
        return;

    m_devicesPage->upsertDevice(*device);
}

void MainWindow::updateDeviceCount()
{
    updateDeviceMetrics();
    m_devicesPage->updateCount();
}

void MainWindow::updateDeviceMetrics()
{
    const QVector<Device> devices = m_deviceRegistry.snapshot();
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
    setScanActionsEnabled(!scanning && canScan);
    m_scanButton->setText(scanning ? QCoreApplication::translate("LeoRadar", "Tarama sürüyor…") : QCoreApplication::translate("LeoRadar", "Taramayı başlat"));
    m_stopButton->setEnabled(scanning);
    m_interfaceCombo->setEnabled(!scanning);
    m_refreshButton->setEnabled(!scanning);
    if (m_targetEdit)
        m_targetEdit->setEnabled(!scanning);
    if (m_timeoutSpinBox)
        m_timeoutSpinBox->setEnabled(!scanning);
}

void MainWindow::setScanActionsEnabled(bool enabled)
{
    m_scanButton->setEnabled(enabled);
    m_overviewPage->setScanEnabled(enabled);
    m_scannerPage->setScanEnabled(enabled);
}
