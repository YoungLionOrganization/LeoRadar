#pragma once

#include "device.h"
#include "network_topology.h"

#include <QString>
#include <QDateTime>
#include <QWidget>
#include <QStringList>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
namespace Motion { class Stack; class ProgressStrip; }
class QFrame;
class QBoxLayout;
class QResizeEvent;
class QEvent;
class LiveDeviceListView;
class LiveTopologyView;

class WorkspacePage final : public QWidget
{
    Q_OBJECT

public:
    explicit WorkspacePage(QWidget *parent = nullptr);

    int intervalSeconds() const;
    bool recordHistory() const;
    void setIntervalSeconds(int seconds);
    void setRecordHistory(bool enabled);

    enum class SessionDisplayState { Stopped, Starting, Scanning, Waiting, Stopping };
    void setSessionState(SessionDisplayState state, bool active, bool startEnabled,
                         const QString &scope, int remainingSeconds,
                         quint64 completedCycles, const QDateTime &lastCompletedUtc);
    void retranslate();
    void setStartEnabled(bool enabled);
    void setTopologySnapshot(const QVector<Device> &devices, const QHostAddress &scope,
                             int prefix, int interfaceIndex,
                             const QVector<TopologyRoute> &routes, bool monitoringActive);
    void selectDevice(const QString &ip);
    QString selectedDevice() const;
    int activeViewIndex() const;
    void setSelectedDeviceDetails(const Device *device);
    void setFullscreenMode(bool enabled);
    void setReducedMotion(bool enabled);
    void openTopologySettings();
    void setScanProgress(quint32 completed, quint32 total);
    void setNetworkInterfaces(const QStringList &labels, const QStringList &cidrs, int currentIndex);
    void setSelectedInterfaceIndex(int index);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void changeEvent(QEvent *event) override;

signals:
    void startRequested();
    void stopRequested();
    void deviceSelected(const QString &ip);
    void fullscreenToggled(bool enabled);
    void interfaceSelectionChanged(int index);

private:
    void updateControls();
    void renderSession();
    void updateResponsiveLayout();
    QBoxLayout *m_sessionActionsLayout{};
    QBoxLayout *m_viewControlsLayout{};
    QBoxLayout *m_viewOptionsLayout{};
    SessionDisplayState m_sessionState{SessionDisplayState::Stopped};
    QString m_sessionScope;
    int m_remainingSeconds{0};
    quint64 m_cycleCount{0};
    QDateTime m_lastCycleUtc;
    quint32 m_scanCompleted{0};
    quint32 m_scanTotal{0};
    Motion::ProgressStrip *m_progressStrip{};
    void handleTopologySelection(const QString &ip);
    void handleListSelection(const QString &ip);

    QPushButton *m_toggleButton{};
    QSpinBox *m_interval{};
    QCheckBox *m_recordHistory{};
    QLabel *m_status{};
    QLabel *m_scope{};
    QLabel *m_completedCycles{};
    QLabel *m_lastCompleted{};
    bool m_active{false};
    bool m_startEnabled{false};
    LiveTopologyView *m_topology{};
    LiveDeviceListView *m_deviceList{};
    Motion::Stack *m_viewStack{};
    bool m_reducedMotion{false};
    QComboBox *m_viewSwitcher{};
    QString m_selectedDeviceIp;
    QLabel *m_topologySummary{};
    QCheckBox *m_showUnverified{};
    QCheckBox *m_animateConnections{};
    QLabel *m_selectedDeviceDetails{};
    QFrame *m_inspector{};
    QPushButton *m_fullscreenButton{};
    QComboBox *m_interfaceSelector{};
    std::optional<Device> m_selectedDevice;
    bool m_fullscreen{false};
};
