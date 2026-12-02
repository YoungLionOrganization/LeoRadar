#include "device_details_widget.h"
#include <QCoreApplication>

#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
QLabel *valueLabel(const QString &objectName)
{
    auto *label = new QLabel("—");
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

QString displayValue(const QString &value, const QString &fallback)
{
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? fallback : trimmed;
}

QString methodName(DiscoveryMethod method)
{
    switch (method) {
    case DiscoveryMethod::Icmp:
        return QStringLiteral("ICMP");
    case DiscoveryMethod::Arp:
        return QStringLiteral("ARP");
    case DiscoveryMethod::ReverseDns:
        return QCoreApplication::translate("LeoRadar", "Reverse DNS");
    case DiscoveryMethod::TcpConnect:
        return QCoreApplication::translate("LeoRadar", "TCP Connect");
    case DiscoveryMethod::Udp:
        return QStringLiteral("UDP");
    }
    return QCoreApplication::translate("LeoRadar", "Bilinmeyen yöntem");
}

QWidget *placeholderPage(const QString &objectName, const QString &message)
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 16, 12, 12);
    auto *label = new QLabel(message);
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    layout->addStretch();
    return page;
}
}

DeviceDetailsWidget::DeviceDetailsWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("DeviceDetailsWidget");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget;
    m_tabs->setObjectName("device-details-tabs");
    m_tabs->setDocumentMode(true);
    root->addWidget(m_tabs);

    auto *overview = new QWidget;
    auto *overviewLayout = new QVBoxLayout(overview);
    overviewLayout->setContentsMargins(12, 12, 12, 12);
    auto *overviewForm = new QFormLayout;
    overviewForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    overviewForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_ip = valueLabel("detail-ip");
    m_hostname = valueLabel("detail-hostname");
    m_status = valueLabel("detail-status");
    m_mac = valueLabel("detail-mac");
    m_vendor = valueLabel("detail-vendor");
    overviewForm->addRow(QCoreApplication::translate("LeoRadar", "IP ADRESİ"), m_ip);
    overviewForm->addRow(QCoreApplication::translate("LeoRadar", "ANA MAKİNE ADI"), m_hostname);
    overviewForm->addRow(QCoreApplication::translate("LeoRadar", "DURUM"), m_status);
    overviewForm->addRow(QCoreApplication::translate("LeoRadar", "MAC ADRESİ"), m_mac);
    overviewForm->addRow(QCoreApplication::translate("LeoRadar", "ÜRETİCİ"), m_vendor);
    overviewLayout->addLayout(overviewForm);
    m_copyIpButton = new QPushButton(QCoreApplication::translate("LeoRadar", "IP adresini kopyala"));
    m_copyIpButton->setObjectName("copy-device-ip");
    m_copyIpButton->setEnabled(false);
    m_copyIpButton->setToolTip(QCoreApplication::translate("LeoRadar", "Seçili cihazın IP adresini panoya kopyala"));
    overviewLayout->addWidget(m_copyIpButton);
    overviewLayout->addStretch();
    m_tabs->addTab(overview, QCoreApplication::translate("LeoRadar", "Özet"));

    auto *connectivity = new QWidget;
    auto *connectivityLayout = new QVBoxLayout(connectivity);
    connectivityLayout->setContentsMargins(12, 12, 12, 12);
    auto *connectivityForm = new QFormLayout;
    connectivityForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    connectivityForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_methods = valueLabel("detail-methods");
    m_latency = valueLabel("detail-latency");
    connectivityForm->addRow(QCoreApplication::translate("LeoRadar", "KEŞİF YÖNTEMLERİ"), m_methods);
    connectivityForm->addRow(QCoreApplication::translate("LeoRadar", "GECİKME"), m_latency);
    connectivityLayout->addLayout(connectivityForm);
    connectivityLayout->addStretch();
    m_tabs->addTab(connectivity, QCoreApplication::translate("LeoRadar", "Bağlantı"));

    m_tabs->addTab(placeholderPage(
        "ports-empty-state",
        QCoreApplication::translate("LeoRadar", "Bu taramada port keşfi yapılmadı. Port bilgileri TCP/UDP taraması eklendiğinde burada gösterilecek.")),
        QCoreApplication::translate("LeoRadar", "Portlar"));
    m_tabs->addTab(placeholderPage(
        "services-empty-state",
        QCoreApplication::translate("LeoRadar", "Henüz servis keşfi yapılmadı. Servis bilgileri ilgili keşif yöntemi çalıştırıldığında gösterilecek.")),
        QCoreApplication::translate("LeoRadar", "Servisler"));
    m_tabs->addTab(placeholderPage(
        "history-empty-state",
        QCoreApplication::translate("LeoRadar", "Cihaz geçmişi henüz kaydedilmiyor. Geçmiş özelliği eklendiğinde önceki tarama kayıtları burada gösterilecek.")),
        QCoreApplication::translate("LeoRadar", "Geçmiş"));

    clear();
}

void DeviceDetailsWidget::setDevice(const Device *device)
{
    if (!device) {
        clear();
        return;
    }

    m_ip->setText(device->address.toString());
    m_hostname->setText(displayValue(device->hostname, QCoreApplication::translate("LeoRadar", "Çözülmedi")));
    m_status->setText(device->reachability == DeviceReachability::Reachable
        ? QCoreApplication::translate("LeoRadar", "Çevrimiçi") : QCoreApplication::translate("LeoRadar", "Bilinmiyor · erişilebilirlik doğrulanmadı"));
    m_mac->setText(displayValue(device->macAddress, QCoreApplication::translate("LeoRadar", "Bulunamadı")));
    m_vendor->setText(displayValue(device->vendor, QCoreApplication::translate("LeoRadar", "Tanımlanmadı")));

    QStringList methods;
    for (const DiscoveryMethod method : device->discoveryMethods)
        methods.append(methodName(method));
    m_methods->setText(methods.isEmpty() ? "—" : methods.join(" · "));

    m_latency->setText(device->latencyMs
        ? QString("%1 ms").arg(*device->latencyMs, 0, 'f', 2)
        : QCoreApplication::translate("LeoRadar", "Ölçülmedi"));
    m_copyIpButton->setEnabled(!device->address.isNull());
}

void DeviceDetailsWidget::clear()
{
    m_ip->setText("—");
    m_hostname->setText("—");
    m_status->setText("—");
    m_mac->setText("—");
    m_vendor->setText("—");
    m_methods->setText("—");
    m_latency->setText("—");
    m_copyIpButton->setEnabled(false);
}

QString DeviceDetailsWidget::ipAddress() const
{
    const QString value = m_ip->text();
    return value == "—" ? QString() : value;
}

QPushButton *DeviceDetailsWidget::copyIpButton() const
{
    return m_copyIpButton;
}
