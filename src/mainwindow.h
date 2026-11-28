#pragma once

#include "scanner.h"

#include <QMainWindow>
#include <QFutureWatcher>
#include <QStandardItemModel>
#include <atomic>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QTableView;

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
    QFutureWatcher<QVector<ScanResult>> *m_watcher{};
    std::atomic_bool m_cancelRequested{false};
    quint64 m_scanGeneration{0};
};
