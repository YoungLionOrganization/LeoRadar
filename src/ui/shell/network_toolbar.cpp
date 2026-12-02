#include "network_toolbar.h"
#include <QCoreApplication>

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSize>
#include <QStyle>

NetworkToolbar::NetworkToolbar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("Topbar");
    setAttribute(Qt::WA_StyledBackground);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(10);

    auto *networkLabel = new QLabel(QCoreApplication::translate("LeoRadar", "AĞ"), this);
    networkLabel->setObjectName("Section");

    m_interfaceCombo = new QComboBox(this);
    m_interfaceCombo->setMinimumWidth(190);
    m_interfaceCombo->setMinimumHeight(40);
    m_interfaceCombo->setAccessibleName(QCoreApplication::translate("LeoRadar", "Taranacak ağ adaptörü"));
    m_interfaceCombo->setSizeAdjustPolicy(
        QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_interfaceCombo->setMinimumContentsLength(16);

    m_refreshButton = new QPushButton(this);
    m_refreshButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_refreshButton->setIconSize(QSize(16, 16));
    m_refreshButton->setFixedSize(40, 40);
    m_refreshButton->setAccessibleName(QCoreApplication::translate("LeoRadar", "Ağ arayüzlerini yenile"));
    m_refreshButton->setToolTip(QCoreApplication::translate("LeoRadar", "Ağ arayüzlerini yenile (F5)"));

    m_scanButton = new QPushButton(QCoreApplication::translate("LeoRadar", "Taramayı başlat"), this);
    m_scanButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_scanButton->setIconSize(QSize(15, 15));
    m_scanButton->setToolTip(
        QCoreApplication::translate("LeoRadar", "Tarayıcı bölümünde belirlediğiniz IPv4 hedefini tara (Ctrl+Enter)"));
    m_scanButton->setObjectName("Primary");

    m_stopButton = new QPushButton(QCoreApplication::translate("LeoRadar", "Durdur"), this);
    m_stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    m_stopButton->setEnabled(false);

    layout->addWidget(networkLabel);
    layout->addWidget(m_interfaceCombo, 1);
    layout->addWidget(m_refreshButton);
    layout->addSpacing(8);
    layout->addWidget(m_scanButton);
    layout->addWidget(m_stopButton);
}

QComboBox *NetworkToolbar::interfaceCombo() noexcept
{
    return m_interfaceCombo;
}

QPushButton *NetworkToolbar::refreshButton() noexcept
{
    return m_refreshButton;
}

QPushButton *NetworkToolbar::scanButton() noexcept
{
    return m_scanButton;
}

QPushButton *NetworkToolbar::stopButton() noexcept
{
    return m_stopButton;
}
