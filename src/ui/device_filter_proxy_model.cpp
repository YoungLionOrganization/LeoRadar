#include "device_filter_proxy_model.h"

#include <QAbstractSocket>
#include <QHostAddress>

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
    m_searchText = normalized;
    invalidateFilter();
}

void DeviceFilterProxyModel::setStatusFilter(const QString &status)
{
    if (m_statusFilter == status)
        return;
    m_statusFilter = status;
    invalidateFilter();
}

bool DeviceFilterProxyModel::filterAcceptsRow(
    int sourceRow, const QModelIndex &sourceParent) const
{
    if (!m_statusFilter.isEmpty()) {
        const auto status = sourceModel()->index(sourceRow, 0, sourceParent);
        const auto online = status.data(Qt::UserRole + 1);
        const QString stableStatus = online.isValid()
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
