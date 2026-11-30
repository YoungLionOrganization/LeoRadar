#pragma once

#include <QWidget>

class QLabel;
class QProgressBar;

class StatusFooter final : public QWidget
{
public:
    explicit StatusFooter(QWidget *parent = nullptr);

    QLabel *statusLabel() noexcept;
    QProgressBar *progressBar() noexcept;

private:
    QLabel *m_statusLabel{};
    QProgressBar *m_progress{};
};
