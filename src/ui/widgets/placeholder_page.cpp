#include "placeholder_page.h"
#include <QCoreApplication>

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

QWidget *createPlaceholderPage(const QString &title,
                               const QString &description,
                               QWidget *parent)
{
    auto *page = new QWidget(parent);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(16);

    auto *heading = new QLabel(title, page);
    heading->setObjectName("PageTitle");
    layout->addWidget(heading);

    auto *panel = new QFrame(page);
    panel->setObjectName("Panel");
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(36, 42, 36, 42);
    panelLayout->setSpacing(12);
    panelLayout->addStretch();

    auto *eyebrow = new QLabel(QCoreApplication::translate("LeoRadar", "YOL HARİTASI"), panel);
    eyebrow->setObjectName("EmptyStateEyebrow");
    eyebrow->setAlignment(Qt::AlignCenter);

    auto *state = new QLabel(QCoreApplication::translate("LeoRadar", "Bu bölüm geliştirme aşamasında"), panel);
    state->setObjectName("ComingSoonTitle");
    state->setAlignment(Qt::AlignCenter);

    auto *body = new QLabel(description, panel);
    body->setObjectName("ComingSoonDescription");
    body->setWordWrap(true);
    body->setAlignment(Qt::AlignCenter);
    body->setMaximumWidth(520);

    panelLayout->addWidget(eyebrow);
    panelLayout->addWidget(state);
    panelLayout->addWidget(body, 0, Qt::AlignHCenter);
    panelLayout->addStretch();

    layout->addWidget(panel, 1);
    return page;
}
