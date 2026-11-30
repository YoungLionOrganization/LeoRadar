#pragma once

#include <QWidget>

class QLineEdit;
class QSpinBox;

class ScannerPage final : public QWidget
{
    Q_OBJECT

public:
    explicit ScannerPage(QWidget *parent = nullptr);

    QLineEdit *targetEdit() noexcept;
    QSpinBox *timeoutSpinBox() noexcept;

signals:
    void useAdapterRequested();
    void scanRequested();

private:
    QLineEdit *m_targetEdit{};
    QSpinBox *m_timeoutSpinBox{};
};
