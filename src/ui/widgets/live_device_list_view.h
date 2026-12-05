#pragma once

#include "device.h"

#include <QWidget>
#include <QVector>

class QTableView;
class QLabel;
class QStackedWidget;
class QAbstractTableModel;

class LiveDeviceListView final : public QWidget
{
    Q_OBJECT

public:
    explicit LiveDeviceListView(QWidget *parent = nullptr);

    void setSnapshot(const QVector<Device> &devices, const QHostAddress &scope, int prefix);
    void setShowUnverified(bool enabled);
    void selectDevice(const QString &ip);
    QString selectedDevice() const;
    void retranslate();
    void updateEmptyState();

signals:
    void deviceSelected(const QString &ip);

private:
    QTableView *m_table{};
    QLabel *m_emptyLabel{};
    QStackedWidget *m_stack{};
    QAbstractTableModel *m_model{};
    QVector<Device> m_devices;
    QString m_selected;
    bool m_showUnverified{true};
    QHostAddress m_scope;
    int m_prefix{-1};
    bool m_syncing{false};
};
