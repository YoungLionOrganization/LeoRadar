#include "scanner_page.h"
#include <QCoreApplication>

#include "scanner.h"

#include <QFrame>
#include <QComboBox>
#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

ScannerPage::ScannerPage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(12);

    auto *title = new QLabel(QCoreApplication::translate("LeoRadar", "Tarayıcı"), this);
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel(
        QCoreApplication::translate("LeoRadar", "Hedef ağı ve tarama hassasiyetini ihtiyacınıza göre ayarlayın."), this);
    subtitle->setObjectName("Subtitle");
    layout->addWidget(title);
    layout->addWidget(subtitle);

    auto *card = new QFrame(this);
    card->setObjectName("Panel");
    card->setMaximumWidth(760);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(22, 22, 22, 22);
    cardLayout->setSpacing(16);

    auto *section = new QLabel(QCoreApplication::translate("LeoRadar", "TARAMA HEDEFİ VE DAVRANIŞI"), card);
    section->setObjectName("Section");
    cardLayout->addWidget(section);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(8);

    auto *targetLabel = new QLabel(QCoreApplication::translate("LeoRadar", "IPv4 ağ aralığı"), card);
    targetLabel->setObjectName("ContextValue");
    m_targetEdit = new QLineEdit(card);
    m_targetEdit->setPlaceholderText("192.168.1.0/24");
    m_targetEdit->setClearButtonEnabled(true);
    m_targetEdit->setMinimumHeight(42);
    m_targetEdit->setAccessibleName(QCoreApplication::translate("LeoRadar", "Taranacak IPv4 CIDR aralığı"));
    targetLabel->setBuddy(m_targetEdit);

    auto *targetHint = new QLabel(
        QCoreApplication::translate("LeoRadar", "CIDR biçimi kullanın (/20–/30). Özel hedeflerde ağ rotasını işletim sistemi seçer."), card);
    targetHint->setObjectName("MetricHint");
    targetHint->setWordWrap(true);

    form->addWidget(targetLabel, 0, 0);
    form->addWidget(m_targetEdit, 0, 1);
    form->addWidget(targetHint, 1, 1);

    auto *timeoutLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Yanıt zaman aşımı"), card);
    timeoutLabel->setObjectName("ContextValue");
    m_timeoutSpinBox = new QSpinBox(card);
    m_timeoutSpinBox->setRange(
        NetworkScanner::MinimumTimeoutMs, NetworkScanner::MaximumTimeoutMs);
    m_timeoutSpinBox->setSingleStep(100);
    m_timeoutSpinBox->setValue(1000);
    m_timeoutSpinBox->setSuffix(" ms");
    m_timeoutSpinBox->setMinimumHeight(42);
    m_timeoutSpinBox->setAccessibleName(QCoreApplication::translate("LeoRadar", "Ping yanıt zaman aşımı"));
    timeoutLabel->setBuddy(m_timeoutSpinBox);

    auto *timeoutHint = new QLabel(
        QCoreApplication::translate("LeoRadar", "Daha yüksek değerler yavaş yanıt veren cihazları yakalayabilir; tarama süresini uzatır."), card);
    timeoutHint->setObjectName("MetricHint");
    timeoutHint->setWordWrap(true);

    form->addWidget(timeoutLabel, 2, 0);
    form->addWidget(m_timeoutSpinBox, 2, 1);
    form->addWidget(timeoutHint, 3, 1);
    auto *profileLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Tarama profili"), card);
    m_profile = new QComboBox(card);
    m_profile->addItem(QCoreApplication::translate("LeoRadar", "Dengeli"));
    m_profile->addItem(QCoreApplication::translate("LeoRadar", "Hızlı"));
    m_profile->addItem(QCoreApplication::translate("LeoRadar", "Düşük yük"));
    m_profile->addItem(QCoreApplication::translate("LeoRadar", "Özel"));
    profileLabel->setBuddy(m_profile);
    form->addWidget(profileLabel, 4, 0);
    form->addWidget(m_profile, 4, 1);

    auto *workersLabel = new QLabel(QCoreApplication::translate("LeoRadar", "Eşzamanlı işçiler"), card);
    m_concurrency = new QSpinBox(card);
    m_concurrency->setRange(NetworkScanner::MinimumConcurrency, NetworkScanner::MaximumConcurrency);
    m_concurrency->setValue(32);
    workersLabel->setBuddy(m_concurrency);
    form->addWidget(workersLabel, 5, 0);
    form->addWidget(m_concurrency, 5, 1);

    m_dns = new QCheckBox(QCoreApplication::translate("LeoRadar", "Ana makine adlarını çöz (DNS)"), card);
    m_neighbors = new QCheckBox(QCoreApplication::translate("LeoRadar", "Komşu tablosundan MAC bilgisi al"), card);
    m_dns->setChecked(true);
    m_neighbors->setChecked(true);
    form->addWidget(m_dns, 6, 1);
    form->addWidget(m_neighbors, 7, 1);
    m_activeArp=new QCheckBox(QCoreApplication::translate("LeoRadar","Aktif ARP (Linux, ek yetki gerekebilir)"),card);
    m_activeArp->setObjectName("ActiveArp");
#ifndef Q_OS_LINUX
    m_activeArp->setEnabled(false);
#endif
    form->addWidget(m_activeArp,8,1);
    m_localServices=new QCheckBox(QCoreApplication::translate("LeoRadar","Yerel servis keşfi (mDNS / SSDP)"),card);
    m_localServices->setObjectName("LocalServices");
    form->addWidget(m_localServices,9,1);
    connect(m_profile, &QComboBox::activated, this, [this](int index) {
        if (index == 3)
            return;
        m_timeoutSpinBox->setValue(index == 1 ? 400 : index == 2 ? 1500 : 1000);
        m_concurrency->setValue(index == 2 ? 8 : 32);
        m_dns->setChecked(index != 1);
        m_neighbors->setChecked(true);
        m_profile->setCurrentIndex(index);
    });
    const auto custom = [this] { m_profile->setCurrentIndex(3); };
    connect(m_timeoutSpinBox, &QSpinBox::valueChanged, this, custom);
    connect(m_concurrency, &QSpinBox::valueChanged, this, custom);
    connect(m_dns, &QCheckBox::toggled, this, custom);
    connect(m_neighbors, &QCheckBox::toggled, this, custom);
    connect(m_activeArp, &QCheckBox::toggled, this, custom);
    connect(m_localServices, &QCheckBox::toggled, this, custom);
    form->setColumnStretch(1, 1);
    cardLayout->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *useAdapterButton = new QPushButton(
        QCoreApplication::translate("LeoRadar", "Etkin adaptörün ağını kullan"), card);
    m_useAdapter = useAdapterButton;
    useAdapterButton->setObjectName("UseAdapterButton");
    useAdapterButton->setToolTip(
        QCoreApplication::translate("LeoRadar", "Hedef alanını seçili ağ adaptörünün IPv4 ağına geri döndür"));
    actions->addWidget(useAdapterButton);
    actions->addStretch();

    m_scanButton = new QPushButton(QCoreApplication::translate("LeoRadar", "Bu ayarlarla tara"), card);
    m_scanButton->setObjectName("Primary");
    m_scanButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    actions->addWidget(m_scanButton);
    cardLayout->addLayout(actions);

    connect(useAdapterButton, &QPushButton::clicked,
            this, &ScannerPage::useAdapterRequested);
    connect(m_scanButton, &QPushButton::clicked,
            this, &ScannerPage::scanRequested);

    layout->addWidget(card, 0, Qt::AlignLeft);
    layout->addStretch();
}

QLineEdit *ScannerPage::targetEdit() noexcept
{
    return m_targetEdit;
}

QSpinBox *ScannerPage::timeoutSpinBox() noexcept
{
    return m_timeoutSpinBox;
}

void ScannerPage::setScanEnabled(bool enabled)
{
    m_scanButton->setEnabled(enabled);
}

int ScannerPage::concurrency() const { return m_concurrency->value(); }
bool ScannerPage::resolveHostnames() const { return m_dns->isChecked(); }
bool ScannerPage::readNeighborTable() const { return m_neighbors->isChecked(); }
bool ScannerPage::activeArp() const { return m_activeArp->isChecked(); }
bool ScannerPage::localServices() const { return m_localServices->isChecked(); }

void ScannerPage::setConfigurationEnabled(bool enabled)
{
    m_profile->setEnabled(enabled);
    m_concurrency->setEnabled(enabled);
    m_dns->setEnabled(enabled);
    m_neighbors->setEnabled(enabled);
    m_localServices->setEnabled(enabled);
#ifdef Q_OS_LINUX
    m_activeArp->setEnabled(enabled);
#endif
    m_useAdapter->setEnabled(enabled);
}
