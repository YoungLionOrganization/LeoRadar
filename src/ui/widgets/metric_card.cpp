#include "metric_card.h"

#include <QLabel>
#include <QVBoxLayout>

MetricCard::MetricCard(const QString &title, const QString &hint, QWidget *parent)
    : QFrame(parent)
{
    setObjectName("Card");

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(6);

    auto *accent = new QFrame(this);
    accent->setObjectName("MetricAccent");
    accent->setFixedSize(34, 3);
    layout->addWidget(accent);

    auto *titleLabel = new QLabel(title, this);
    titleLabel->setObjectName("MetricTitle");
    titleLabel->setWordWrap(true);

    m_valueLabel = new QLabel(QStringLiteral("—"), this);
    m_valueLabel->setObjectName("MetricValue");

    auto *hintLabel = new QLabel(hint, this);
    hintLabel->setObjectName("MetricHint");
    hintLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(m_valueLabel);
    layout->addWidget(hintLabel);
}

QLabel *MetricCard::valueLabel() noexcept
{
    return m_valueLabel;
}

const QLabel *MetricCard::valueLabel() const noexcept
{
    return m_valueLabel;
}
