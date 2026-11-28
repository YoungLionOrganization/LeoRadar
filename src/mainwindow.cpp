#include "mainwindow.h"

#include <QComboBox>
#include <QFrame>
#include <QAbstractItemView>
#include <QMetaObject>
#include <QHostInfo>
#include <QNetworkAddressEntry>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QProgressBar>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

namespace {
QString appStyle()
{
    return R"(
        QWidget { background: #0b1020; color: #e5eaf5; font-family: "Inter", "Noto Sans", sans-serif; font-size: 13px; }
        QFrame#Panel { background: #111a2e; border: 1px solid #24324d; border-radius: 14px; }
        QLabel#Title { font-size: 25px; font-weight: 700; color: #f5f8ff; }
        QLabel#Subtitle { color: #8fa3c4; font-size: 13px; }
        QLabel#Section { color: #a9bbd8; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
        QComboBox { background: #0c1528; border: 1px solid #2b3b59; border-radius: 8px; padding: 10px 12px; color: #f1f5ff; min-height: 20px; }
        QComboBox:focus { border: 1px solid #398bff; }
        QPushButton { background: #1b2942; border: 1px solid #344967; border-radius: 8px; padding: 10px 16px; font-weight: 600; }
        QPushButton:hover { background: #263957; }
        QPushButton#Primary { background: #1769e0; border: 1px solid #398bff; color: white; }
        QPushButton#Primary:hover { background: #287cf0; }
        QPushButton:disabled { color: #63718a; background: #182338; border-color: #26344d; }
        QTableView { background: #0e1729; alternate-background-color: #111e34; border: 1px solid #24324d; border-radius: 10px; gridline-color: #1d2a40; selection-background-color: #193e70; selection-color: white; }
        QHeaderView::section { background: #16233a; color: #8fa3c4; padding: 10px; border: none; font-weight: 700; }
        QProgressBar { background: #16233a; border: none; border-radius: 4px; height: 7px; }
        QProgressBar::chunk { background: #3287ff; border-radius: 4px; }
    )";
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_watcher(new QFutureWatcher<QVector<ScanResult>>(this))
{
    setWindowTitle("LeoRadar");
    resize(1040, 700);
    setMinimumSize(780, 560);
    setStyleSheet(appStyle());

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(18);

    auto *heading = new QVBoxLayout;
    auto *title = new QLabel("LeoRadar");
    title->setObjectName("Title");
    auto *subtitle = new QLabel("Ağ adaptörünü seç, tek tıkla yerel ağını tara.");
    subtitle->setObjectName("Subtitle");
    heading->addWidget(title);
    heading->addWidget(subtitle);
    root->addLayout(heading);

    auto *panel = new QFrame;
    panel->setObjectName("Panel");
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(18, 16, 18, 18);
    panelLayout->setSpacing(12);

    auto *section = new QLabel("AĞ ARAYÜZÜ");
    section->setObjectName("Section");
    panelLayout->addWidget(section);

    auto *networkRow = new QHBoxLayout;
    m_interfaceCombo = new QComboBox;
    m_interfaceCombo->setMinimumWidth(320);
    m_interfaceCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_interfaceCombo->setMinimumContentsLength(32);
    m_refreshButton = new QPushButton("Arayüzleri yenile");
    networkRow->addWidget(m_interfaceCombo, 1);
    networkRow->addWidget(m_refreshButton);
    panelLayout->addLayout(networkRow);

    auto *actionRow = new QHBoxLayout;
    m_scanButton = new QPushButton("Yerel ağı tara");
    m_scanButton->setObjectName("Primary");
    m_stopButton = new QPushButton("Durdur");
    m_stopButton->setEnabled(false);
    actionRow->addWidget(m_scanButton);
    actionRow->addWidget(m_stopButton);
    actionRow->addStretch();
    panelLayout->addLayout(actionRow);
    root->addWidget(panel);

    auto *resultsHeader = new QHBoxLayout;
    auto *resultsTitle = new QLabel("Bulunan cihazlar");
    resultsTitle->setStyleSheet("font-size: 17px; font-weight: 700;");
    m_countLabel = new QLabel("0 cihaz");
    m_countLabel->setStyleSheet("color: #8fa3c4;");
    resultsHeader->addWidget(resultsTitle);
    resultsHeader->addStretch();
    resultsHeader->addWidget(m_countLabel);
    root->addLayout(resultsHeader);

    m_model = new QStandardItemModel(0, 3, this);
    m_model->setHorizontalHeaderLabels({"IP ADRESİ", "HOSTNAME", "DURUM"});
    m_table = new QTableView;
    m_table->setModel(m_model);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    root->addWidget(m_table, 1);

    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 1);
    m_progress->setValue(0);
    m_progress->hide();
    root->addWidget(m_progress);

    m_statusLabel = new QLabel("Hazır · Tarama yalnızca seçtiğiniz IPv4 ağında yapılır.");
    m_statusLabel->setStyleSheet("color: #8fa3c4;");
    root->addWidget(m_statusLabel);
    setCentralWidget(central);

    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::detectNetwork);
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::stopScan);
    connect(m_watcher, &QFutureWatcher<QVector<ScanResult>>::finished,
            this, &MainWindow::handleScanFinished);
    connect(m_interfaceCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (m_interfaceCombo->currentIndex() < 0)
            return;
        m_statusLabel->setText("Seçili arayüz: " + m_interfaceCombo->currentText()
                               + " · Taramayı başlatmaya hazır.");
    });

    detectNetwork();
}

MainWindow::~MainWindow()
{
    m_cancelRequested = true;
    if (m_watcher->isRunning()) m_watcher->waitForFinished();
}

QString MainWindow::selectedInterfaceCidr() const
{
    return m_interfaceCombo->currentData().toString();
}

void MainWindow::detectNetwork()
{
    const QString previousInterface = m_interfaceCombo->currentData(Qt::UserRole + 1).toString();
    m_interfaceCombo->clear();

    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp)
            || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack))
            continue;

        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress address = entry.ip();
            if (address.protocol() != QAbstractSocket::IPv4Protocol
                || address.isLoopback() || address.isLinkLocal()
                || address.isMulticast() || address.isNull())
                continue;

            const int prefix = entry.prefixLength();
            if (prefix < 0 || prefix > 32)
                continue;

            // Keep valid adapters visible even when their subnet is outside the
            // scanner's current safe host-count limit; the scan validator explains
            // the supported range after the user selects that adapter.
            const QString cidr = address.toString() + "/" + QString::number(prefix);
            const QString interfaceName = iface.name().isEmpty()
                ? iface.humanReadableName() : iface.name();
            const QString label = QString("%1  ·  %2/%3")
                .arg(interfaceName, address.toString(), QString::number(prefix));

            m_interfaceCombo->addItem(label, cidr);
            m_interfaceCombo->setItemData(m_interfaceCombo->count() - 1,
                                          interfaceName, Qt::UserRole + 1);
        }
    }

    int selectedIndex = -1;
    for (int i = 0; i < m_interfaceCombo->count(); ++i) {
        if (m_interfaceCombo->itemData(i, Qt::UserRole + 1).toString() == previousInterface) {
            selectedIndex = i;
            break;
        }
    }
    if (selectedIndex >= 0)
        m_interfaceCombo->setCurrentIndex(selectedIndex);

    const bool hasNetwork = m_interfaceCombo->count() > 0;
    m_scanButton->setEnabled(hasNetwork);
    if (hasNetwork) {
        m_statusLabel->setText(QString("%1 ağ arayüzü bulundu. Birini seçip yerel ağ taramasını başlatabilirsiniz.")
                                   .arg(m_interfaceCombo->count()));
    } else {
        m_statusLabel->setText("Taranabilir aktif IPv4 arayüzü bulunamadı. Wi-Fi veya Ethernet bağlantınızı kontrol edin.");
    }
}

void MainWindow::startScan()
{
    const QString selectedCidr = selectedInterfaceCidr();
    if (selectedCidr.isEmpty()) {
        QMessageBox::warning(this, "Ağ arayüzü bulunamadı",
                             "Önce taranabilir bir Wi-Fi veya Ethernet arayüzü seçin.");
        return;
    }

    ScanRequest request;
    QString error;
    if (!NetworkScanner::parseCidr(selectedCidr, request, error)) {
        QMessageBox::warning(this, "Yerel ağ desteklenmiyor", error);
        return;
    }

    m_model->removeRows(0, m_model->rowCount());
    m_countLabel->setText("0 cihaz bulundu");
    m_cancelRequested = false;
    const quint64 scanGeneration = ++m_scanGeneration;
    m_statusLabel->setText("Yerel ağ taranıyor: " + selectedCidr);
    m_progress->setRange(0, 0);
    m_progress->show();
    setScanning(true);

    m_watcher->setFuture(QtConcurrent::run([this, request, scanGeneration] {
        return NetworkScanner::scan(
            request,
            [this] { return m_cancelRequested.load(); },
            [this, scanGeneration](const ScanResult &result) {
                QMetaObject::invokeMethod(this, [this, result, scanGeneration] {
                    if (scanGeneration != m_scanGeneration)
                        return;

                    addResult(result);
                    m_countLabel->setText(QString("%1 cihaz bulundu").arg(m_model->rowCount()));

                    // Reverse DNS is independent of the scan and never blocks a probe worker.
                    const QString ip = result.ip;
                    QHostInfo::lookupHost(ip, this, [this, ip, scanGeneration](const QHostInfo &info) {
                        if (scanGeneration != m_scanGeneration
                            || info.error() != QHostInfo::NoError
                            || info.hostName() == ip)
                            return;

                        addResult({ip, info.hostName(), "Çevrimiçi"});
                    });
                }, Qt::QueuedConnection);
            });
    }));
}
void MainWindow::stopScan()
{
    m_cancelRequested = true;
    m_stopButton->setEnabled(false);
    m_statusLabel->setText("Tarama durduruluyor…");
}

void MainWindow::handleScanFinished()
{
    const QVector<ScanResult> results = m_watcher->result();

    // Reconcile the final snapshot in case the completion event was delivered
    // before one of the queued live UI updates.
    for (const ScanResult &result : results) {
        if (m_model->findItems(result.ip, Qt::MatchExactly, 0).isEmpty())
            addResult(result);
    }

    m_countLabel->setText(QString("%1 cihaz bulundu").arg(results.size()));
    m_statusLabel->setText(m_cancelRequested
        ? "Tarama kullanıcı tarafından durduruldu."
        : QString("Tarama tamamlandı · %1 aktif cihaz bulundu.").arg(results.size()));
    m_progress->hide();
    setScanning(false);
}

void MainWindow::addResult(const ScanResult &result)
{
    const auto existing = m_model->findItems(result.ip, Qt::MatchExactly, 0);
    if (!existing.isEmpty()) {
        const int row = existing.constFirst()->row();
        m_model->item(row, 1)->setText(result.hostname.isEmpty() ? "—" : result.hostname);
        m_model->item(row, 2)->setText(result.status);
        return;
    }

    m_model->appendRow({
        new QStandardItem(result.ip),
        new QStandardItem(result.hostname.isEmpty() ? "—" : result.hostname),
        new QStandardItem(result.status)
    });
}

void MainWindow::setScanning(bool scanning)
{
    m_scanButton->setEnabled(!scanning);
    m_stopButton->setEnabled(scanning);
    m_interfaceCombo->setEnabled(!scanning);
    m_refreshButton->setEnabled(!scanning);
}
