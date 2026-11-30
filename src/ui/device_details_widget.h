#pragma once

#include "device.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QTabWidget;

class DeviceDetailsWidget final : public QWidget
{
public:
    explicit DeviceDetailsWidget(QWidget *parent = nullptr);

    void setDevice(const Device *device);
    void clear();

    QString ipAddress() const;
    QPushButton *copyIpButton() const;

private:
    QTabWidget *m_tabs{nullptr};
    QLabel *m_ip{nullptr};
    QLabel *m_hostname{nullptr};
    QLabel *m_status{nullptr};
    QLabel *m_mac{nullptr};
    QLabel *m_vendor{nullptr};
    QLabel *m_methods{nullptr};
    QLabel *m_latency{nullptr};
    QPushButton *m_copyIpButton{nullptr};
};
