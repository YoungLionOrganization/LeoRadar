#pragma once

#include "scanner.h"
#include "device.h"
#include "scan_history.h"
#include "oui_database.h"
#include "live_scan_cycle.h"
#include "desktop_status.h"
#include <QElapsedTimer>
#include <memory>

#include <QMainWindow>
#include <functional>

class QComboBox;
class QLabel;
class QPushButton;
class QProgressBar;
class QStackedWidget;
class NavigationRail;
class OverviewPage;
class ScannerPage;
class DevicesPage;
class NetworkMapPage;
class HistoryPage;
class ScanController;
class DiscoveryService;
class DeviceInventoryService;
class QLineEdit;
class QSpinBox;
class QTimer;
class QCheckBox;
class LanguageManager;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr, LanguageManager *languageManager = nullptr);
    void refreshLanguage();
    ~MainWindow() override;

private slots:
    void detectNetwork();
    void startScan();
    void stopScan();
    void handleScanFinished(const ScanReport &report);

private:
    void toggleLiveMonitoring();
    void updateLiveControls();
    void stopLiveMonitoring();
    void setStatusMessage(std::function<QString()> formatter);
    void setScanning(bool scanning);
    void setScanActionsEnabled(bool enabled);
    void addResult(const ScanResult &result,
                   DiscoveryMethod method = DiscoveryMethod::Icmp);
    void addObservation(const DeviceObservation &observation);
    void navigateTo(int page);
    void updateDeviceCount();
    void updateDeviceMetrics();
    QString selectedInterfaceCidr() const;

    void publishDesktopStatus();
    std::unique_ptr<DesktopStatus> m_desktopStatus;
    QTimer *m_desktopTimer{};
    QCheckBox *m_desktopSharing{};
    QLabel *m_desktopShareState{};
    QTimer *m_liveTimer{};
    QTimer *m_liveClock{};
    QPushButton *m_liveButton{};
    QSpinBox *m_liveInterval{};
    QCheckBox *m_liveHistory{};
    QLabel *m_liveStatus{};
    bool m_liveMonitoring{false};
    bool m_liveFirstCycle{false};
    bool m_liveRecordHistory{true};
    quint64 m_liveCompleted{0};
    QDateTime m_liveLastComplete;
    std::optional<ScanRequest> m_liveRequest;
    std::optional<LiveScanCycle> m_liveCycle;
    QComboBox *m_interfaceCombo{};
    QLineEdit *m_searchEdit{};
    QLineEdit *m_targetEdit{};
    QSpinBox *m_timeoutSpinBox{};
    QPushButton *m_scanButton{};
    QPushButton *m_stopButton{};
    QPushButton *m_refreshButton{};
    QLabel *m_statusLabel{};
    QProgressBar *m_progress{};
    QStackedWidget *m_pages{};
    OverviewPage *m_overviewPage{};
    ScannerPage *m_scannerPage{};
    DevicesPage *m_devicesPage{};
    NetworkMapPage *m_mapPage{};
    HistoryPage *m_historyPage{};
    OuiDatabase m_oui;
    std::unique_ptr<ScanHistory> m_history;
    std::optional<HistoryEntry> m_pendingHistory;
    QElapsedTimer m_scanTimer;
    NavigationRail *m_navigation{};
    ScanController *m_scanController{};
    DiscoveryService *m_discoveryService{};
    DeviceInventoryService *m_deviceInventory{};
    quint64 m_scanGeneration{0};
    std::function<QString()> m_statusFormatter;
};
