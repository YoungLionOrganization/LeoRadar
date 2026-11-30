#include "device_details_widget.h"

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
        return QStringLiteral("Reverse DNS");
    case DiscoveryMethod::TcpConnect:
        return QStringLiteral("TCP Connect");
    case DiscoveryMethod::Udp:
        return QStringLiteral("UDP");
    }
    return QStringLiteral("Bilinmeyen yöntem");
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
    overviewForm->addRow("IP ADRESİ", m_ip);
    overviewForm->addRow("ANA MAKİNE ADI", m_hostname);
    overviewForm->addRow("DURUM", m_status);
    overviewForm->addRow("MAC ADRESİ", m_mac);
    overviewForm->addRow("ÜRETİCİ", m_vendor);
    overviewLayout->addLayout(overviewForm);
    m_copyIpButton = new QPushButton("IP adresini kopyala");
    m_copyIpButton->setObjectName("copy-device-ip");
    m_copyIpButton->setEnabled(false);
    m_copyIpButton->setToolTip("Seçili cihazın IP adresini panoya kopyala");
    overviewLayout->addWidget(m_copyIpButton);
    overviewLayout->addStretch();
    m_tabs->addTab(overview, "Özet");

    auto *connectivity = new QWidget;
    auto *connectivityLayout = new QVBoxLayout(connectivity);
    connectivityLayout->setContentsMargins(12, 12, 12, 12);
    auto *connectivityForm = new QFormLayout;
    connectivityForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    connectivityForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_methods = valueLabel("detail-methods");
    m_latency = valueLabel("detail-latency");
    connectivityForm->addRow("KEŞİF YÖNTEMLERİ", m_methods);
    connectivityForm->addRow("GECİKME", m_latency);
    connectivityLayout->addLayout(connectivityForm);
    connectivityLayout->addStretch();
    m_tabs->addTab(connectivity, "Bağlantı");

    m_tabs->addTab(placeholderPage(
        "ports-empty-state",
        "Bu taramada port keşfi yapılmadı. Port bilgileri TCP/UDP taraması eklendiğinde burada gösterilecek."),
        "Portlar");
    m_tabs->addTab(placeholderPage(
        "services-empty-state",
        "Henüz servis keşfi yapılmadı. Servis bilgileri ilgili keşif yöntemi çalıştırıldığında gösterilecek."),
        "Servisler");
    m_tabs->addTab(placeholderPage(
        "history-empty-state",
        "Cihaz geçmişi henüz kaydedilmiyor. Geçmiş özelliği eklendiğinde önceki tarama kayıtları burada gösterilecek."),
        "Geçmiş");

    clear();
}

void DeviceDetailsWidget::setDevice(const Device *device)
{
    if (!device) {
        clear();
        return;
    }

    m_ip->setText(device->address.toString());
    m_hostname->setText(displayValue(device->hostname, "Çözülmedi"));
    m_status->setText(device->reachability == DeviceReachability::Reachable
        ? "Çevrimiçi" : "Bilinmiyor · erişilebilirlik doğrulanmadı");
    m_mac->setText(displayValue(device->macAddress, "Bulunamadı"));
    m_vendor->setText(displayValue(device->vendor, "Tanımlanmadı"));

    QStringList methods;
    for (const DiscoveryMethod method : device->discoveryMethods)
        methods.append(methodName(method));
    m_methods->setText(methods.isEmpty() ? "—" : methods.join(" · "));

    m_latency->setText(device->latencyMs
        ? QString("%1 ms").arg(*device->latencyMs, 0, 'f', 2)
        : "Ölçülmedi");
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
