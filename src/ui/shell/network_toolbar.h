#pragma once

#include <QWidget>

class QComboBox;
class QPushButton;

class NetworkToolbar final : public QWidget
{
public:
    explicit NetworkToolbar(QWidget *parent = nullptr);

    QComboBox *interfaceCombo() noexcept;
    QPushButton *refreshButton() noexcept;
    QPushButton *scanButton() noexcept;
    QPushButton *stopButton() noexcept;

private:
    QComboBox *m_interfaceCombo{};
    QPushButton *m_refreshButton{};
    QPushButton *m_scanButton{};
    QPushButton *m_stopButton{};
};
