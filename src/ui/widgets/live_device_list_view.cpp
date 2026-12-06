#include "live_device_list_view.h"

#include <QAbstractTableModel>
#include <QAbstractSocket>
#include <QCoreApplication>
#include <QDateTime>
#include <QHeaderView>
#include <QLabel>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QItemSelectionModel>
#include <QLocale>
#include <QStringList>
#include <QSignalBlocker>
#include <QSet>
#include <QTableView>
#include <QVBoxLayout>
#include <algorithm>

namespace {
QString trList(const char *text)
{
    return QCoreApplication::translate("LeoRadar", text);
}

enum Column {
    AddressColumn,
    HostnameColumn,
    VendorColumn,
    StatusColumn,
    LastSeenColumn,
    ColumnCount
};

class LiveDeviceListModel final : public QAbstractTableModel
{
public:
    explicit LiveDeviceListModel(QObject *parent = nullptr)
        : QAbstractTableModel(parent)
    {
    }

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : m_devices.size();
    }

    int columnCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : ColumnCount;
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_devices.size())
            return {};

        const Device &device = m_devices.at(index.row());
        if (role == Qt::UserRole)
            return device.address.toString();

        if (role == Qt::ToolTipRole) {
            QStringList details{device.address.toString()};
            if (!device.hostname.isEmpty()) details.append(device.hostname);
            if (!device.vendor.isEmpty()) details.append(device.vendor);
            if (!device.macAddress.isEmpty())
                details.append(trList("MAC: %1").arg(device.macAddress));
            details.append(statusText(device));
            return details.join(QLatin1Char('\n'));
        }

        if (role == Qt::DecorationRole && index.column() == StatusColumn) {
            const QColor color = device.notObservedInLatestScan ? QColor(128, 137, 150)
                : device.reachability == DeviceReachability::Reachable ? QColor(46, 160, 100)
                : QColor(205, 151, 45);
            QPixmap dot(14, 14);
            dot.fill(Qt::transparent);
            QPainter painter(&dot);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawEllipse(QRectF(3, 3, 8, 8));
            painter.end();
            return QIcon(dot);
        }
        if (role != Qt::DisplayRole)
            return {};

        switch (index.column()) {
        case AddressColumn: return device.address.toString();
        case HostnameColumn:
            return device.hostname.isEmpty() ? trList("—") : device.hostname;
        case VendorColumn:
            return device.vendor.isEmpty() ? trList("—") : device.vendor;
        case StatusColumn: return statusText(device);
        case LastSeenColumn:
            return device.lastObservedUtc.isValid()
                ? QLocale().toString(device.lastObservedUtc.toLocalTime(), QLocale::ShortFormat)
                : trList("Kaydedilmedi");
        default: return {};
        }
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
            return {};
        switch (section) {
        case AddressColumn: return trList("IP adresi");
        case HostnameColumn: return trList("Ana makine adı");
        case VendorColumn: return trList("Üretici");
        case StatusColumn: return trList("Durum");
        case LastSeenColumn: return trList("Son görülme");
        default: return {};
        }
    }

    void setDevices(const QVector<Device> &devices, bool showUnverified)
    {
        QVector<Device> desired;
        desired.reserve(devices.size());
        for (const auto &device : devices) {
            if (showUnverified || device.reachability == DeviceReachability::Reachable)
                desired.append(device);
        }
        std::sort(desired.begin(), desired.end(), [](const Device &a, const Device &b) {
            return a.address.toIPv4Address() < b.address.toIPv4Address();
        });

        QSet<QString> wantedAddresses;
        for (const auto &device : desired)
            wantedAddresses.insert(device.address.toString());

        // Remove absent rows in contiguous ranges, from the bottom upward.
        for (int row = m_devices.size() - 1; row >= 0;) {
            if (wantedAddresses.contains(m_devices.at(row).address.toString())) {
                --row;
                continue;
            }
            int first = row;
            while (first > 0
                   && !wantedAddresses.contains(m_devices.at(first - 1).address.toString()))
                --first;
            beginRemoveRows(QModelIndex(), first, row);
            for (int removeRow = row; removeRow >= first; --removeRow)
                m_devices.removeAt(removeRow);
            endRemoveRows();
            row = first - 1;
        }

        for (int targetRow = 0; targetRow < desired.size(); ++targetRow) {
            const QString address = desired.at(targetRow).address.toString();
            if (targetRow >= m_devices.size()
                || m_devices.at(targetRow).address.toString() != address) {
                int existingRow = -1;
                for (int row = targetRow + 1; row < m_devices.size(); ++row) {
                    if (m_devices.at(row).address.toString() == address) {
                        existingRow = row;
                        break;
                    }
                }

                if (existingRow >= 0) {
                    const bool moveStarted = beginMoveRows(
                        QModelIndex(), existingRow, existingRow, QModelIndex(), targetRow);
                    Q_ASSERT(moveStarted);
                    const Device moved = m_devices.takeAt(existingRow);
                    m_devices.insert(targetRow, moved);
                    endMoveRows();
                } else {
                    beginInsertRows(QModelIndex(), targetRow, targetRow);
                    m_devices.insert(targetRow, desired.at(targetRow));
                    endInsertRows();
                }
            }

            if (!sameDevice(m_devices.at(targetRow), desired.at(targetRow))) {
                m_devices[targetRow] = desired.at(targetRow);
                emit dataChanged(index(targetRow, 0),
                                 index(targetRow, ColumnCount - 1),
                                 {Qt::DisplayRole, Qt::ToolTipRole, Qt::DecorationRole});
            }
        }
    }

    int rowForAddress(const QString &ip) const
    {
        for (int row = 0; row < m_devices.size(); ++row) {
            if (m_devices.at(row).address.toString() == ip)
                return row;
        }
        return -1;
    }

private:
    static bool sameDevice(const Device &left, const Device &right)
    {
        return left.address == right.address
            && left.hostname == right.hostname
            && left.macAddress == right.macAddress
            && left.vendor == right.vendor
            && left.latencyMs == right.latencyMs
            && left.discoveryMethods == right.discoveryMethods
            && left.reachability == right.reachability
            && left.lastObservedUtc == right.lastObservedUtc
            && left.notObservedInLatestScan == right.notObservedInLatestScan;
    }

    static QString statusText(const Device &device)
    {
        if (device.notObservedInLatestScan)
            return trList("Son tamamlanan taramada gözlemlenmedi");
        return device.reachability == DeviceReachability::Reachable
            ? trList("Erişilebilir") : trList("Şu anda doğrulanmadı");
    }

    QVector<Device> m_devices;
};
}

LiveDeviceListView::LiveDeviceListView(QWidget *parent)
    : QWidget(parent),
      m_table(new QTableView(this)),
      m_model(new LiveDeviceListModel(this))
{
    setObjectName(QStringLiteral("LiveDeviceListView"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget(this);
    m_emptyLabel = new QLabel(m_stack);
    m_emptyLabel->setObjectName(QStringLiteral("WorkspaceDeviceListEmptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    m_stack->addWidget(m_table);
    m_stack->addWidget(m_emptyLabel);
    layout->addWidget(m_stack);

    m_table->setObjectName(QStringLiteral("WorkspaceDeviceTable"));
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideRight);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->horizontalHeader()->setMinimumSectionSize(80);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(AddressColumn, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(HostnameColumn, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(VendorColumn, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(StatusColumn, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(LastSeenColumn, QHeaderView::ResizeToContents);
    m_table->setAccessibleName(trList("Canlı cihaz listesi"));
    m_table->setAccessibleDescription(trList(
        "Cihaz ayrıntılarını görmek için bir satır seçin. Liste, topoloji görünümüyle aynı canlı envanteri kullanır."));

    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &current) {
        if (m_syncing)
            return;
        const QString ip = current.isValid()
            ? current.data(Qt::UserRole).toString() : QString();
        if (m_selected == ip)
            return;
        m_selected = ip;
        emit deviceSelected(m_selected);
    });
}

void LiveDeviceListView::setSnapshot(const QVector<Device> &devices, const QHostAddress &scope, int prefix)
{
    const QString previousSelection = m_selected;
    m_scope = scope;
    m_prefix = prefix;
    m_devices.clear();
    if (scope.protocol() == QAbstractSocket::IPv4Protocol && prefix >= 0 && prefix <= 32) {
        for (const auto &device : devices) {
            if (device.address.protocol() == QAbstractSocket::IPv4Protocol
                && device.address.isInSubnet(scope, prefix))
                m_devices.append(device);
        }
    }
    m_syncing = true;
    static_cast<LiveDeviceListModel *>(m_model)->setDevices(m_devices, m_showUnverified);
    selectDevice(previousSelection);
    m_syncing = false;
    updateEmptyState();
}

void LiveDeviceListView::setShowUnverified(bool enabled)
{
    if (m_showUnverified == enabled)
        return;
    m_showUnverified = enabled;
    const auto snapshot = m_devices;
    setSnapshot(snapshot, m_scope, m_prefix);
}

void LiveDeviceListView::selectDevice(const QString &ip)
{
    const bool wasSyncing = m_syncing;
    m_syncing = true;
    const int row = static_cast<LiveDeviceListModel *>(m_model)->rowForAddress(ip);
    m_selected = row >= 0 ? ip : QString();
    const QSignalBlocker blocker(m_table->selectionModel());
    if (row >= 0) {
        const auto index = m_model->index(row, AddressColumn);
        m_table->setCurrentIndex(index);
        m_table->selectRow(row);
    } else {
        m_table->clearSelection();
        m_table->setCurrentIndex({});
    }
    m_syncing = wasSyncing;
}

QString LiveDeviceListView::selectedDevice() const
{
    return m_selected;
}

void LiveDeviceListView::retranslate()
{
    m_table->setAccessibleName(trList("Canlı cihaz listesi"));
    m_table->setAccessibleDescription(trList(
        "Cihaz ayrıntılarını görmek için bir satır seçin. Liste, topoloji görünümüyle aynı canlı envanteri kullanır."));
    m_model->headerDataChanged(Qt::Horizontal, 0, ColumnCount - 1);
    if (m_model->rowCount() > 0)
        m_model->dataChanged(m_model->index(0, 0), m_model->index(m_model->rowCount()-1, ColumnCount-1), {Qt::DisplayRole, Qt::ToolTipRole});
    updateEmptyState();
}

void LiveDeviceListView::updateEmptyState()
{
    if (m_model->rowCount() > 0) {
        m_stack->setCurrentWidget(m_table);
        return;
    }
    m_emptyLabel->setText(m_devices.isEmpty()
        ? trList("Bu kapsamda cihaz bulunamadı")
        : trList("Mevcut görünürlük filtresine uyan cihaz yok"));
    m_stack->setCurrentWidget(m_emptyLabel);
}
