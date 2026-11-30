#pragma once

#include <QWidget>
#include <QString>

class QLabel;

class OverviewPage final : public QWidget
{
    Q_OBJECT

public:
    explicit OverviewPage(QWidget *parent = nullptr);

    void setTargetSummary(const QString &target);
    void setDeviceMetrics(int discovered, int online, int unknown);
    void resetOpenPorts();

signals:
    void scanRequested();

private:
    QLabel *m_discoveredValue{};
    QLabel *m_onlineValue{};
    QLabel *m_unknownValue{};
    QLabel *m_portsValue{};
    QLabel *m_targetSummary{};
};
