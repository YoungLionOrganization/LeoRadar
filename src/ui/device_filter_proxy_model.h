#pragma once

#include <QSortFilterProxyModel>

// Shared model roles: never sort or filter using translated display text.
namespace DeviceModelRole {
constexpr int DeviceOnlineRole = Qt::UserRole + 1;
constexpr int DeviceMissedRole = Qt::UserRole + 2;
constexpr int DeviceObservedRole = Qt::UserRole + 3;
constexpr int DeviceLatencyRole = Qt::UserRole + 4;
}

class DeviceFilterProxyModel final : public QSortFilterProxyModel
{
public:
    explicit DeviceFilterProxyModel(QObject *parent = nullptr);

    void setSearchText(const QString &text);
    void setStatusFilter(const QString &status);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &sourceLeft,
                  const QModelIndex &sourceRight) const override;

private:
    QString m_searchText;
    QString m_statusFilter;
};
