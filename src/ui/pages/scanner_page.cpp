#include "scanner_page.h"
#include <QCoreApplication>

#include "scanner.h"

#include <QFrame>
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
    form->setColumnStretch(1, 1);
    cardLayout->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *useAdapterButton = new QPushButton(
        QCoreApplication::translate("LeoRadar", "Etkin adaptörün ağını kullan"), card);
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
