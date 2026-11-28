#pragma once

#include <QMainWindow>
#include <QFutureWatcher>
#include <QStandardItemModel>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QTableView;
class QTimer;
struct ScanResult;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void detectNetwork();
    void startScan();
    void stopScan();
    void handleScanFinished();

private:
    void setScanning(bool scanning);
    void addResult(const ScanResult &result);
    QString selectedInterfaceCidr() const;

    QComboBox *m_interfaceCombo{};
    QLineEdit *m_cidrEdit{};
    QPushButton *m_scanButton{};
    QPushButton *m_stopButton{};
    QLabel *m_statusLabel{};
    QLabel *m_countLabel{};
    QProgressBar *m_progress{};
    QTableView *m_table{};
    QStandardItemModel *m_model{};
    QFutureWatcher<ScanResult> *m_watcher{};
    QTimer *m_scanTimer{};
    int m_completed{};
    int m_total{};
    bool m_cancelRequested{};
};
