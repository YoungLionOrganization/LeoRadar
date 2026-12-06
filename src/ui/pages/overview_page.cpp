#include "overview_page.h"
#include <QCoreApplication>

#include "widgets/metric_card.h"
#include "widgets/motion.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

OverviewPage::OverviewPage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(12);

    auto *title = new QLabel(QCoreApplication::translate("LeoRadar", "Genel Bakış"), this);
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel(
        QCoreApplication::translate("LeoRadar", "Yerel ağınızın genel durumu ve son keşif özeti."), this);
    subtitle->setObjectName("Subtitle");
    layout->addWidget(title);
    layout->addWidget(subtitle);

    auto *metrics = new QGridLayout;
    metrics->setSpacing(14);

    auto *discoveredCard = new MetricCard(
        QCoreApplication::translate("LeoRadar", "BULUNAN CİHAZLAR"), QCoreApplication::translate("LeoRadar", "Bu taramada bulunan cihazlar"), this);
    auto *onlineCard = new MetricCard(
        QCoreApplication::translate("LeoRadar", "ÇEVRİMİÇİ"), QCoreApplication::translate("LeoRadar", "ICMP yanıtı alınan cihazlar"), this);
    auto *unknownCard = new MetricCard(
        QCoreApplication::translate("LeoRadar", "BİLİNMEYEN"), QCoreApplication::translate("LeoRadar", "Diğer keşif yöntemleri eklenecek"), this);
    auto *portsCard = new MetricCard(
        QCoreApplication::translate("LeoRadar", "AÇIK PORTLAR"), QCoreApplication::translate("LeoRadar", "Port taraması henüz etkin değil"), this);

    m_discoveredValue = discoveredCard->valueLabel();
    m_onlineValue = onlineCard->valueLabel();
    m_unknownValue = unknownCard->valueLabel();
    m_portsValue = portsCard->valueLabel();

    metrics->addWidget(discoveredCard, 0, 0);
    metrics->addWidget(onlineCard, 0, 1);
    metrics->addWidget(unknownCard, 0, 2);
    metrics->addWidget(portsCard, 0, 3);
    layout->addLayout(metrics);

    auto *welcome = new QFrame(this);
    welcome->setObjectName("EmptyState");
    auto *welcomeLayout = new QVBoxLayout(welcome);
    welcomeLayout->setContentsMargins(20, 16, 20, 16);
    welcomeLayout->setSpacing(8);

    auto *welcomeCopy = new QVBoxLayout;
    welcomeCopy->setSpacing(8);

    auto *eyebrow = new QLabel(QCoreApplication::translate("LeoRadar", "HIZLI KEŞİF"), welcome);
    eyebrow->setObjectName("EmptyStateEyebrow");
    auto *welcomeTitle = new QLabel(
        QCoreApplication::translate("LeoRadar", "Ağınızı keşfetmeye hazır mısınız?"), welcome);
    welcomeTitle->setObjectName("EmptyStateTitle");
    welcomeTitle->setWordWrap(true);
    auto *welcomeText = new QLabel(
        QCoreApplication::translate("LeoRadar", "Wi-Fi veya Ethernet adaptörünüzü seçin. LeoRadar yerel IPv4 ağınızı otomatik algılar ve tek tıklamayla taramayı başlatır."), welcome);
    welcomeText->setObjectName("Subtitle");
    welcomeText->setWordWrap(true);

    welcomeCopy->addWidget(eyebrow);
    welcomeCopy->addWidget(welcomeTitle);
    welcomeCopy->addWidget(welcomeText);

    m_scanButton = new QPushButton(QCoreApplication::translate("LeoRadar", "Taramayı başlat"), welcome);
    m_scanButton->setObjectName("Primary");
    m_scanButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_scanButton->setMinimumWidth(150);
    connect(m_scanButton, &QPushButton::clicked,
            this, &OverviewPage::scanRequested);

    welcomeLayout->addLayout(welcomeCopy);
    welcomeLayout->addStretch();
    welcomeLayout->addWidget(m_scanButton, 0, Qt::AlignLeft);

    auto *overviewCards = new QHBoxLayout;
    overviewCards->setSpacing(14);
    overviewCards->addWidget(welcome, 2);

    auto *contextCard = new QFrame(this);
    contextCard->setObjectName("Panel");
    contextCard->setMinimumWidth(220);

    auto *contextLayout = new QVBoxLayout(contextCard);
    contextLayout->setContentsMargins(16, 16, 16, 16);
    contextLayout->setSpacing(6);

    auto *contextHeading = new QLabel(QCoreApplication::translate("LeoRadar", "TARAMA BAĞLAMI"), contextCard);
    contextHeading->setObjectName("Section");
    auto *targetCaption = new QLabel(QCoreApplication::translate("LeoRadar", "TARAMA HEDEFİ"), contextCard);
    targetCaption->setObjectName("MetricHint");

    m_targetSummary = new QLabel(QCoreApplication::translate("LeoRadar", "Etkin IPv4 adaptörü bekleniyor"), contextCard);
    m_targetSummary->setObjectName("ContextValue");
    m_targetSummary->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_targetSummary->setWordWrap(true);

    auto *modeCaption = new QLabel(QCoreApplication::translate("LeoRadar", "TARAMA MODU"), contextCard);
    modeCaption->setObjectName("MetricHint");
    auto *modeValue = new QLabel(QCoreApplication::translate("LeoRadar", "Hızlı tarama · ICMP keşfi"), contextCard);
    modeValue->setObjectName("ContextMode");

    auto *divider = new QFrame(contextCard);
    divider->setObjectName("SidebarDivider");
    divider->setFixedHeight(1);

    auto *contextHint = new QLabel(QCoreApplication::translate("LeoRadar", "Hedefi Tarayıcı’da düzenleyin."), contextCard);
    contextHint->setObjectName("MetricHint");
    contextHint->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    contextHint->setWordWrap(true);

    contextLayout->addWidget(contextHeading);
    contextLayout->addWidget(targetCaption);
    contextLayout->addWidget(m_targetSummary);
    contextLayout->addWidget(divider);
    contextLayout->addWidget(modeCaption);
    contextLayout->addWidget(modeValue);
    contextLayout->addWidget(contextHint);
    contextLayout->addStretch();

    overviewCards->addWidget(contextCard, 1);
    layout->addLayout(overviewCards);
    layout->addStretch();
}

void OverviewPage::setTargetSummary(const QString &target)
{
    m_targetSummary->setText(target);
}

void OverviewPage::setDeviceMetrics(int discovered, int online, int unknown)
{
    const auto update=[](QLabel *label,int value) {
        const auto next=QString::number(value);
        if (label->text()==next) return;
        label->setText(next);
        Motion::flash(label);
    };
    update(m_discoveredValue,discovered);
    update(m_onlineValue,online);
    update(m_unknownValue,unknown);
}

void OverviewPage::resetOpenPorts()
{
    m_portsValue->setText(QStringLiteral("—"));
}

void OverviewPage::setScanEnabled(bool enabled)
{
    m_scanButton->setEnabled(enabled);
}
