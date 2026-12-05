#include "workspace_page.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QString trWorkspace(const char *text)
{
    return QCoreApplication::translate("LeoRadar", text);
}

QLabel *makeCaption(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName("MetricHint");
    return label;
}

QLabel *makeValue(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName("ContextValue");
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}
}

WorkspacePage::WorkspacePage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(14);

    auto *title = new QLabel(trWorkspace("Canlı İzleme"), this);
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel(
        trWorkspace("Yerel ağınızdaki cihazları tek bir oturum boyunca izleyin."),
        this);
    subtitle->setObjectName("Subtitle");
    subtitle->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(subtitle);

    auto *controls = new QFrame(this);
    controls->setObjectName("Panel");
    auto *controlsLayout = new QGridLayout(controls);
    controlsLayout->setContentsMargins(16, 14, 16, 14);
    controlsLayout->setHorizontalSpacing(18);
    controlsLayout->setVerticalSpacing(8);

    auto *controlsTitle = new QLabel(trWorkspace("OTURUM KONTROLLERİ"), controls);
    controlsTitle->setObjectName("Section");
    controlsLayout->addWidget(controlsTitle, 0, 0, 1, 3);

    m_toggleButton = new QPushButton(trWorkspace("Canlı izlemeyi başlat"), controls);
    m_toggleButton->setObjectName("Primary");
    m_toggleButton->setMinimumWidth(190);
    m_toggleButton->setMinimumHeight(38);
    controlsLayout->addWidget(m_toggleButton, 1, 0, 2, 1);

    auto *intervalLabel = makeCaption(trWorkspace("TARAMA ARALIĞI"), controls);
    m_interval = new QSpinBox(controls);
    m_interval->setObjectName("WorkspaceInterval");
    m_interval->setRange(1, 300);
    m_interval->setValue(5);
    m_interval->setSuffix(QStringLiteral(" s"));
    m_interval->setToolTip(trWorkspace("Tarama bittikten sonra beklenecek süre"));
    intervalLabel->setBuddy(m_interval);
    controlsLayout->addWidget(intervalLabel, 1, 1);
    controlsLayout->addWidget(m_interval, 2, 1);

    m_recordHistory = new QCheckBox(trWorkspace("Her turu geçmişe kaydet"), controls);
    m_recordHistory->setObjectName("WorkspaceRecordHistory");
    m_recordHistory->setChecked(true);
    m_recordHistory->setToolTip(
        trWorkspace("Etkin olduğunda tamamlanan her tur tarama geçmişine eklenir."));
    controlsLayout->addWidget(m_recordHistory, 1, 2, 2, 1);
    controlsLayout->setColumnStretch(2, 1);
    layout->addWidget(controls);

    auto *session = new QFrame(this);
    session->setObjectName("Panel");
    auto *sessionLayout = new QGridLayout(session);
    sessionLayout->setContentsMargins(16, 12, 16, 12);
    sessionLayout->setHorizontalSpacing(20);
    sessionLayout->setVerticalSpacing(6);

    auto *sessionTitle = new QLabel(trWorkspace("OTURUM DURUMU"), session);
    sessionTitle->setObjectName("Section");
    sessionLayout->addWidget(sessionTitle, 0, 0, 1, 2);

    sessionLayout->addWidget(makeCaption(trWorkspace("DURUM"), session), 1, 0);
    m_status = makeValue(trWorkspace("Canlı izleme kapalı"), session);
    m_status->setObjectName("WorkspaceStatus");
    sessionLayout->addWidget(m_status, 2, 0);

    sessionLayout->addWidget(makeCaption(trWorkspace("TARAMA KAPSAMI"), session), 1, 1);
    m_scope = makeValue(trWorkspace("Etkin IPv4 adaptörü bekleniyor"), session);
    m_scope->setObjectName("WorkspaceScope");
    sessionLayout->addWidget(m_scope, 2, 1);

    sessionLayout->addWidget(makeCaption(trWorkspace("TAMAMLANAN TUR"), session), 3, 0);
    m_completedCycles = makeValue(QStringLiteral("0"), session);
    m_completedCycles->setObjectName("WorkspaceCompletedCycles");
    sessionLayout->addWidget(m_completedCycles, 4, 0);

    sessionLayout->addWidget(makeCaption(trWorkspace("SON TAMAMLANMA"), session), 3, 1);
    m_lastCompleted = makeValue(QStringLiteral("—"), session);
    m_lastCompleted->setObjectName("WorkspaceLastCompleted");
    sessionLayout->addWidget(m_lastCompleted, 4, 1);
    layout->addWidget(session);

    auto *visualization = new QFrame(this);
    visualization->setObjectName("EmptyState");
    auto *visualizationLayout = new QVBoxLayout(visualization);
    visualizationLayout->setContentsMargins(22, 20, 22, 20);
    visualizationLayout->setSpacing(8);

    auto *eyebrow = new QLabel(trWorkspace("CANLI AĞ GÖRÜNÜMÜ"), visualization);
    eyebrow->setObjectName("EmptyStateEyebrow");
    auto *visualizationTitle = new QLabel(
        trWorkspace("Ağ topolojisi bu alanda görüntülenecek"), visualization);
    visualizationTitle->setObjectName("EmptyStateTitle");
    visualizationTitle->setWordWrap(true);
    auto *visualizationHint = new QLabel(
        trWorkspace("İzleme oturumu ve cihaz envanteri bu sayfadan bağımsız kalır. "
                    "Topoloji ve alternatif görünümler aynı canlı veriyi kullanacaktır."),
        visualization);
    visualizationHint->setObjectName("Subtitle");
    visualizationHint->setWordWrap(true);
    visualizationLayout->addWidget(eyebrow);
    visualizationLayout->addWidget(visualizationTitle);
    visualizationLayout->addWidget(visualizationHint);
    layout->addWidget(visualization, 1);

    connect(m_toggleButton, &QPushButton::clicked, this, [this] {
        if (m_active)
            emit stopRequested();
        else
            emit startRequested();
    });
    updateControls();
}

int WorkspacePage::intervalSeconds() const
{
    return m_interval->value();
}

bool WorkspacePage::recordHistory() const
{
    return m_recordHistory->isChecked();
}

void WorkspacePage::setIntervalSeconds(int seconds)
{
    m_interval->setValue(qBound(m_interval->minimum(), seconds, m_interval->maximum()));
}

void WorkspacePage::setRecordHistory(bool enabled)
{
    m_recordHistory->setChecked(enabled);
}

void WorkspacePage::setSessionStatus(const QString &status)
{
    m_status->setText(status);
}

void WorkspacePage::setScopeSummary(const QString &scope)
{
    m_scope->setText(scope);
}

void WorkspacePage::setSessionMetrics(quint64 completedCycles, const QString &lastCompleted)
{
    m_completedCycles->setText(QString::number(completedCycles));
    m_lastCompleted->setText(lastCompleted.isEmpty() ? QStringLiteral("—") : lastCompleted);
}

void WorkspacePage::setSessionActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    updateControls();
}

void WorkspacePage::retranslate()
{
    updateControls();
}

void WorkspacePage::setStartEnabled(bool enabled)
{
    if (m_startEnabled == enabled)
        return;
    m_startEnabled = enabled;
    updateControls();
}

void WorkspacePage::updateControls()
{
    m_toggleButton->setText(m_active
        ? trWorkspace("Canlı izlemeyi durdur")
        : trWorkspace("Canlı izlemeyi başlat"));
    m_toggleButton->setEnabled(m_active || m_startEnabled);
    m_interval->setEnabled(!m_active && m_startEnabled);
    m_recordHistory->setEnabled(!m_active && m_startEnabled);
}
