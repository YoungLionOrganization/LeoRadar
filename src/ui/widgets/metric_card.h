#pragma once

#include <QFrame>
#include <QString>

class QLabel;

class MetricCard final : public QFrame
{
public:
    explicit MetricCard(const QString &title, const QString &hint,
                        QWidget *parent = nullptr);

    QLabel *valueLabel() noexcept;
    const QLabel *valueLabel() const noexcept;

private:
    QLabel *m_valueLabel{};
};
