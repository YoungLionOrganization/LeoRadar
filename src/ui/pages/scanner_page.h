#pragma once

#include <QWidget>

class QPushButton;
class QLineEdit;
class QSpinBox;

class ScannerPage final : public QWidget
{
    Q_OBJECT

public:
    explicit ScannerPage(QWidget *parent = nullptr);

    QLineEdit *targetEdit() noexcept;
    QSpinBox *timeoutSpinBox() noexcept;

    void setScanEnabled(bool enabled);

signals:
    void useAdapterRequested();
    void scanRequested();

private:
    QPushButton *m_scanButton{};
    QLineEdit *m_targetEdit{};
    QSpinBox *m_timeoutSpinBox{};
};
