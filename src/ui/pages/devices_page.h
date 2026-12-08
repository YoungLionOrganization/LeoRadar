#pragma once
#include "device.h"
#include <QWidget>
class QComboBox;
class QLabel;
class QLineEdit;
class QStandardItemModel;
class QTableView;
class DeviceFilterProxyModel;
class DeviceDetailsWidget;
class QStackedWidget;
class DevicesPage final : public QWidget {
    Q_OBJECT
public:
    explicit DevicesPage(QWidget *parent = nullptr);
    QComboBox *statusFilter() const;
    QLineEdit *searchEdit() const;
    QLabel *countLabel() const;
    QTableView *tableView() const;
    QStandardItemModel *sourceModel() const;
    DeviceFilterProxyModel *proxyModel() const;
    DeviceDetailsWidget *detailsWidget() const;
    void clearDevices();
    void removeDevice(const QString &ip);
    void upsertDevice(const Device &device);
    void updateCount();
    void retranslateDynamic();
    void setSelectedDevice(const Device *device);
    bool selectAddress(const QString &ip);
signals:
    void deviceCopied(const QString &ipAddress);
    void statusMessageRequested(const QString &message);
    void deviceSelectionChanged(const QString &ipAddress);
private:
    QComboBox *m_statusFilter{};
    QLineEdit *m_searchEdit{};
    QLabel *m_countLabel{};
    QTableView *m_table{};
    QStandardItemModel *m_model{};
    DeviceFilterProxyModel *m_proxy{};
    DeviceDetailsWidget *m_details{};
    QStackedWidget *m_stack{};
    QWidget *m_empty{};
    QWidget *m_noResults{};
};
