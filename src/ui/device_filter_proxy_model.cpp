#include "device_filter_proxy_model.h"

#include <QAbstractSocket>
#include <QHostAddress>

using namespace DeviceModelRole;

DeviceFilterProxyModel::DeviceFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
}

void DeviceFilterProxyModel::setSearchText(const QString &text)
{
    const QString normalized = text.trimmed();
    if (m_searchText == normalized)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_searchText = normalized;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_searchText = normalized;
    invalidateFilter();
#endif
}

void DeviceFilterProxyModel::setStatusFilter(const QString &status)
{
    if (m_statusFilter == status)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_statusFilter = status;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_statusFilter = status;
    invalidateFilter();
#endif
}

bool DeviceFilterProxyModel::filterAcceptsRow(
    int sourceRow, const QModelIndex &sourceParent) const
{
    if (!m_statusFilter.isEmpty()) {
        const auto status = sourceModel()->index(sourceRow, 0, sourceParent);
        const auto online = status.data(DeviceOnlineRole);
        const auto missed = status.data(DeviceMissedRole);
        const QString stableStatus = missed.toBool()
            ? QStringLiteral("Son turda görülmedi")
            : online.isValid()
                ? (online.toBool() ? QStringLiteral("Çevrimiçi") : QStringLiteral("Bilinmiyor"))
                : status.data().toString();
        if (stableStatus != m_statusFilter)
            return false;
    }

    if (m_searchText.isEmpty())
        return true;

    for (int column = 0; column < sourceModel()->columnCount(sourceParent); ++column) {
        const QString value = sourceModel()->index(sourceRow, column, sourceParent)
                                  .data().toString();
        if (value.contains(m_searchText, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

bool DeviceFilterProxyModel::lessThan(
    const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const
{
    if (sourceLeft.column() == 5 && sourceRight.column() == 5) {
        const auto left = sourceLeft.data(DeviceLatencyRole);
        const auto right = sourceRight.data(DeviceLatencyRole);
        // Missing measurements remain at the end in either sort direction.
        if (left.isValid() != right.isValid())
            return sortOrder() == Qt::AscendingOrder ? left.isValid() : !left.isValid();
        if (!left.isValid())
            return false;
        return left.toDouble() < right.toDouble();
    }
    if (sourceLeft.column() == 1 && sourceRight.column() == 1) {
        QHostAddress leftAddress;
        QHostAddress rightAddress;
        if (leftAddress.setAddress(sourceLeft.data().toString())
            && rightAddress.setAddress(sourceRight.data().toString())
            && leftAddress.protocol() == QAbstractSocket::IPv4Protocol
            && rightAddress.protocol() == QAbstractSocket::IPv4Protocol) {
            return leftAddress.toIPv4Address() < rightAddress.toIPv4Address();
        }
    }
    return QSortFilterProxyModel::lessThan(sourceLeft, sourceRight);
}
