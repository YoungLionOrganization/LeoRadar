#include "device_details_widget.h"
#include <QCoreApplication>

#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QRegularExpression>
#include <QLocale>
#include <QPushButton>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
QLabel *valueLabel(const QString &objectName)
{
    auto *label = new QLabel("—");
    label->setObjectName(objectName);
    label->setTextFormat(Qt::PlainText);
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
    case DiscoveryMethod::Mdns:
        return QStringLiteral("mDNS");
    case DiscoveryMethod::Ssdp:
        return QStringLiteral("SSDP");
    }
    return QCoreApplication::translate("LeoRadar", "Bilinmeyen yöntem");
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

    auto *history = new QWidget;
    auto *historyLayout = new QVBoxLayout(history);
    m_historyHint = new QLabel(history);
    m_historyHint->setWordWrap(true);
    m_historyHint->setTextFormat(Qt::PlainText);
    historyLayout->addWidget(m_historyHint);
    m_historyList = new QListWidget(history);
    m_historyList->setObjectName("device-history-list");
    historyLayout->addWidget(m_historyList);
    m_tabs->addTab(history, QCoreApplication::translate("LeoRadar", "Geçmiş"));

    clear();
}

void DeviceDetailsWidget::setDevice(const Device *device)
{
    if (!device) {
        clear();
        return;
    }

    m_selectedDevice = *device;
    m_ip->setText(device->address.toString());
    m_hostname->setText(displayValue(device->hostname, QCoreApplication::translate("LeoRadar", "Çözülmedi")));
    QString status=device->notObservedInLatestScan?QCoreApplication::translate("LeoRadar","Son turda görülmedi"):
        device->reachability == DeviceReachability::Reachable
        ? QCoreApplication::translate("LeoRadar", "Çevrimiçi") : QCoreApplication::translate("LeoRadar", "Bilinmiyor · erişilebilirlik doğrulanmadı");
    if (device->lastObservedUtc.isValid()) status+=QLatin1Char('\n')+QCoreApplication::translate("LeoRadar","Son gözlem: %1")
        .arg(QLocale().toString(device->lastObservedUtc.toLocalTime(),QLocale::ShortFormat));
    m_status->setText(status);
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
    refreshHistory();
}

void DeviceDetailsWidget::clear()
{
    m_selectedDevice.reset();
    m_ip->setText("—");
    m_hostname->setText("—");
    m_status->setText("—");
    m_mac->setText("—");
    m_vendor->setText("—");
    m_methods->setText("—");
    m_latency->setText("—");
    m_copyIpButton->setEnabled(false);
    refreshHistory();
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

void DeviceDetailsWidget::setHistory(const QVector<HistoryEntry> &entries)
{
    m_history=entries;
    refreshHistory();
}

void DeviceDetailsWidget::refreshHistory()
{
    m_historyList->clear();
    const auto tr=[](const char *s){return QCoreApplication::translate("LeoRadar",s);};
    if (!m_selectedDevice) {
        m_historyHint->setText(tr("Geçmişi görmek için cihaz seçin."));
        return;
    }
    const auto normalize=[](QString mac) {
        mac=mac.trimmed().toLower().replace('-',':');
        static const QRegularExpression valid(QStringLiteral("^[0-9a-f]{2}(:[0-9a-f]{2}){5}$"));
        if (!valid.match(mac).hasMatch() || mac==QStringLiteral("00:00:00:00:00:00")
            || (mac.left(2).toUInt(nullptr,16)&1u)) return QString();
        return mac;
    };
    const auto mac=normalize(m_selectedDevice->macAddress);
    m_historyHint->setText(mac.isEmpty() ? tr("MAC yok · Yalnızca IP eşleşmeleri; cihaz kimliği doğrulanmadı.")
        : tr("MAC eşleşmeleri · Önceki taramalardaki gözlemler."));
    for (const auto &entry:m_history) {
        QStringList addresses;
        for (const auto &device:entry.devices) {
            if (!mac.isEmpty() ? normalize(device.macAddress)==mac : device.address==m_selectedDevice->address)
                addresses.append(device.address.toString());
        }
        if (addresses.isEmpty()) continue;
        addresses.removeDuplicates();
        m_historyList->addItem(QLocale().toString(entry.startedUtc.toLocalTime(),QLocale::ShortFormat)
            + QStringLiteral(" · ")+addresses.join(QStringLiteral(", ")));
    }
    if (m_historyList->count()==0) m_historyList->addItem(tr("Eşleşen geçmiş gözlemi yok."));
}
