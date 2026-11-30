#pragma once

#include <QFrame>

class QLabel;

class MetricCard final : public QFrame
{
    Q_OBJECT

public:
    explicit MetricCard(const QString &title, const QString &hint,
                        QWidget *parent = nullptr);

    QLabel *valueLabel() const;

private:
    QLabel *m_valueLabel{};
};
