#include "navigation_rail.h"
#include "../widgets/younglion_icons.h"
#include <QCoreApplication>

#include <QHBoxLayout>
#include <QList>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QSize>
#include <QStringList>
#include <QStyle>
#include <QVBoxLayout>

NavigationRail::NavigationRail(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("Sidebar");
    setAttribute(Qt::WA_StyledBackground);
    setFixedWidth(196);

    auto *sideLayout = new QVBoxLayout(this);
    sideLayout->setContentsMargins(16, 18, 16, 16);
    sideLayout->setSpacing(10);

    auto *brandRow = new QWidget(this);
    auto *brandLayout = new QHBoxLayout(brandRow);
    brandLayout->setContentsMargins(0, 0, 0, 8);
    brandLayout->setSpacing(10);

    auto *brandMark = new QLabel("LR", brandRow);
    brandMark->setObjectName("BrandMark");
    brandMark->setAlignment(Qt::AlignCenter);

    auto *brand = new QLabel("LeoRadar", brandRow);
    brand->setObjectName("Brand");

    brandLayout->addWidget(brandMark);
    brandLayout->addWidget(brand);
    brandLayout->addStretch();
    sideLayout->addWidget(brandRow);

    auto *navCaption = new QLabel(QCoreApplication::translate("LeoRadar", "ÇALIŞMA ALANI"), this);
    navCaption->setObjectName("Section");
    sideLayout->addWidget(navCaption);

    m_navigation = new QListWidget(this);
    m_navigation->setObjectName("Navigation");
    m_navigation->setIconSize(QSize(18, 18));
    m_navigation->setSpacing(4);
    m_navigation->setUniformItemSizes(true);
    m_navigation->setAccessibleName(QCoreApplication::translate("LeoRadar", "Ana gezinme"));

    const QList<QStyle::StandardPixmap> navIcons = {
        QStyle::SP_ComputerIcon, QStyle::SP_FileDialogListView,
        QStyle::SP_DirIcon, QStyle::SP_DriveNetIcon,
        QStyle::SP_FileDialogContentsView, QStyle::SP_FileDialogInfoView,
        QStyle::SP_ComputerIcon
    };
    const QStringList assetIds = {"analytics/dashboard", "devices/desktop", "navigation/map",
        "network/signal", "time/history", "interface/settings", "network/live"};
    const QStringList sections = {
        QCoreApplication::translate("LeoRadar", "Genel Bakış"),
        QCoreApplication::translate("LeoRadar", "Cihazlar"),
        QCoreApplication::translate("LeoRadar", "Ağ Haritası"),
        QCoreApplication::translate("LeoRadar", "Tarayıcı"),
        QCoreApplication::translate("LeoRadar", "Geçmiş"),
        QCoreApplication::translate("LeoRadar", "Ayarlar"),
        QCoreApplication::translate("LeoRadar", "Canlı İzleme")
    };

    for (qsizetype i = 0; i < sections.size(); ++i) {
        const auto icon = youngLionIcon(assetIds.at(i));
        auto *item = new QListWidgetItem(icon.isNull() ? style()->standardIcon(navIcons.at(i)) : icon, sections.at(i));
        item->setToolTip(sections.at(i));
        m_navigation->addItem(item);
    }

    m_navigation->setToolTip(QCoreApplication::translate("LeoRadar", "Bölümler arasında gezin"));
    m_navigation->setAccessibleDescription(
        QCoreApplication::translate("LeoRadar", "Ok tuşlarıyla bölümler arasında gezinebilirsiniz."));
    sideLayout->addWidget(m_navigation, 1);

    auto *version = new QLabel("LEORADAR  ·  0.1.0", this);
    version->setObjectName("MetricHint");
    sideLayout->addWidget(version);

    connect(m_navigation, &QListWidget::currentRowChanged,
            this, &NavigationRail::pageSelected);
    m_navigation->setCurrentRow(0);
}

int NavigationRail::currentPage() const
{
    return m_navigation->currentRow();
}

void NavigationRail::setCurrentPage(int page)
{
    if (page >= 0 && page < m_navigation->count())
        m_navigation->setCurrentRow(page);
}
