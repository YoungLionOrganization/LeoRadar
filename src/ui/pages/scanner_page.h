#pragma once

#include <QWidget>

class QPushButton;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;

class ScannerPage final : public QWidget
{
    Q_OBJECT

public:
    explicit ScannerPage(QWidget *parent = nullptr);

    QLineEdit *targetEdit() noexcept;
    QSpinBox *timeoutSpinBox() noexcept;

    int concurrency() const;
    bool resolveHostnames() const;
    bool readNeighborTable() const;
    bool activeArp() const;
    bool localServices() const;
    void setConfigurationEnabled(bool enabled);
    void setScanEnabled(bool enabled);

signals:
    void useAdapterRequested();
    void scanRequested();

private:
    QPushButton *m_scanButton{};
    QLineEdit *m_targetEdit{};
    QSpinBox *m_timeoutSpinBox{};
    QSpinBox *m_concurrency{};
    QComboBox *m_profile{};
    QCheckBox *m_dns{};
    QCheckBox *m_neighbors{};
    QCheckBox *m_activeArp{};
    QCheckBox *m_localServices{};
    QPushButton *m_useAdapter{};
};
