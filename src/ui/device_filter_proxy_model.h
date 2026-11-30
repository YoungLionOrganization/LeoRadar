#pragma once

#include <QSortFilterProxyModel>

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
