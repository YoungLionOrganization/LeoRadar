#include "status_footer.h"
#include <QCoreApplication>

#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

StatusFooter::StatusFooter(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_progress = new QProgressBar(this);
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 1);
    m_progress->setValue(0);
    m_progress->hide();

    m_statusLabel = new QLabel(
        QCoreApplication::translate("LeoRadar", "Hazır · Yalnızca seçtiğiniz IPv4 ağı taranır."), this);
    m_statusLabel->setObjectName("StatusFooter");
    m_statusLabel->setAccessibleName(QCoreApplication::translate("LeoRadar", "Tarama durumu"));

    layout->addWidget(m_progress);
    layout->addWidget(m_statusLabel);
}

QLabel *StatusFooter::statusLabel() noexcept
{
    return m_statusLabel;
}

QProgressBar *StatusFooter::progressBar() noexcept
{
    return m_progress;
}
