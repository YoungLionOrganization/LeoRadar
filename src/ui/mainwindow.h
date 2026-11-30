#pragma once

#include "scanner.h"
#include "device.h"

#include <QMainWindow>
#include <QFutureWatcher>
#include <QStandardItemModel>
#include <atomic>

class QComboBox;
class QLabel;
class QPushButton;
class QProgressBar;
class QTableView;
class DeviceFilterProxyModel;
class QSortFilterProxyModel;
class QStackedWidget;
class QListWidget;
class QLineEdit;
class QSpinBox;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void detectNetwork();
    void startScan();
    void stopScan();
    void handleScanFinished();

private:
    void setScanning(bool scanning);
    void addResult(const ScanResult &result,
                   DiscoveryMethod method = DiscoveryMethod::Icmp);
    void addObservation(const DeviceObservation &observation);
    void navigateTo(int page);
    void updateDeviceDetails();
    void updateDeviceCount();
    void updateDeviceMetrics();
    QString selectedInterfaceCidr() const;

    QComboBox *m_interfaceCombo{};
    QComboBox *m_statusFilter{};
    QLineEdit *m_searchEdit{};
    QLineEdit *m_targetEdit{};
    QSpinBox *m_timeoutSpinBox{};
    QPushButton *m_scanButton{};
    QPushButton *m_stopButton{};
    QPushButton *m_refreshButton{};
    QPushButton *m_copyIpButton{};
    QLabel *m_statusLabel{};
    QLabel *m_countLabel{};
    QLabel *m_discoveredValue{};
    QLabel *m_onlineValue{};
    QLabel *m_unknownValue{};
    QLabel *m_portsValue{};
    QLabel *m_targetSummary{};
    QLabel *m_detailIp{};
    QLabel *m_detailHostname{};
    QLabel *m_detailStatus{};
    QLabel *m_detailMac{};
    QLabel *m_detailVendor{};
    QLabel *m_detailLatency{};
    QProgressBar *m_progress{};
    QTableView *m_table{};
    QStandardItemModel *m_model{};
    DeviceFilterProxyModel *m_proxy{};
    QStackedWidget *m_pages{};
    QListWidget *m_navigation{};
    QFutureWatcher<ScanReport> *m_watcher{};
    DeviceRegistry m_deviceRegistry;
    std::atomic_bool m_cancelRequested{false};
    quint64 m_scanGeneration{0};
};
