#include "mainwindow.h"
#include "neighbor_table.h"
#include "network_interface_discovery.h"

#include <QAbstractItemView>
#include <QAbstractSocket>
#include <QComboBox>
#include <QApplication>
#include <QClipboard>
#include <QFrame>
#include <QFileDialog>
#include <QSaveFile>
#include <QTextStream>
#include <QStringConverter>
#include <QMenu>
#include <QAction>
#include <QToolButton>
#include <QSpinBox>
#include <QFontDatabase>
#include <QColor>
#include <QBrush>
#include <QGridLayout>
#include <QHeaderView>
#include <QHostInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QList>
#include <QMessageBox>
#include <QMetaObject>
#include <QProgressBar>
#include <QStyle>
#include <QShortcut>
#include <QKeySequence>
#include <QSize>
#include <QListWidgetItem>
#include <QPushButton>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QStackedWidget>
#include <QSplitter>
#include <QTableView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

class DeviceFilterProxyModel final : public QSortFilterProxyModel
{
public:
    explicit DeviceFilterProxyModel(QObject *parent = nullptr)
        : QSortFilterProxyModel(parent)
    {
        setDynamicSortFilter(true);
    }

    void setSearchText(const QString &text)
    {
        if (m_searchText == text)
            return;
        m_searchText = text.trimmed();
        invalidateFilter();
    }

    void setStatusFilter(const QString &status)
    {
        if (m_statusFilter == status)
            return;
        m_statusFilter = status;
        invalidateFilter();
    }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        if (!m_statusFilter.isEmpty()
            && sourceModel()->index(sourceRow, 0, sourceParent).data().toString() != m_statusFilter)
            return false;

        if (m_searchText.isEmpty())
            return true;

        for (int column = 0; column < sourceModel()->columnCount(sourceParent); ++column) {
            const QString value = sourceModel()->index(sourceRow, column, sourceParent)
                                      .data().toString();
            if (value.contains(m_searchText, Qt::CaseInsensitive))
                return true;
        }
        return false;
    }

private:
    QString m_searchText;
    QString m_statusFilter;
};

namespace {
QString csvField(QString value)
{
    value.replace('"', "\"\"");
    return "\"" + value + "\"";
}

QString appStyle()
{
    // Centralized visual tokens: keep widget styling consistent across pages.
    return R"(
        QWidget {
            background: #0D1520;
            color: #E6EDF5;
            font-family: "Inter", "Noto Sans", sans-serif;
            font-size: 13px;
        }
        QMainWindow, QWidget#qt_scrollarea_viewport { background: #0D1520; }
        QFrame#Sidebar { background: #111C2B; border: none; }
        QLabel#Brand { color: #F3F7FC; font-size: 21px; font-weight: 800; padding: 2px 0; }
        QLabel#BrandMark { color: #FFFFFF; background: #1678B7; border: 1px solid #2796DC; border-radius: 9px; font-size: 12px; font-weight: 850; min-width: 34px; min-height: 34px; }
        QLabel#BrandAccent { color: #53B9FF; }
        QLabel#Section { color: #8298AD; font-size: 10px; font-weight: 750; letter-spacing: 1.25px; }
        QLabel#PageTitle { color: #F3F7FC; font-size: 25px; font-weight: 750; }
        QLabel#Subtitle { color: #9FB1C3; font-size: 12px; }
        QLabel#MetricTitle { color: #9FB1C3; font-size: 10px; font-weight: 750; letter-spacing: .8px; }
        QLabel#MetricValue { color: #F4F8FC; font-size: 30px; font-weight: 750; }
        QLabel#MetricHint { color: #7F93A7; font-size: 11px; }
        QLabel#ContextValue { color: #E6EDF5; font-size: 13px; font-weight: 650; }
        QLabel#ContextMode { color: #D6E3EF; font-size: 12px; font-weight: 600; }
        QLabel#StatusFooter { color: #A7B8C9; background: #111C2B; border: 1px solid #263748; border-radius: 8px; padding: 9px 12px; }
        QLabel#EmptyStateEyebrow { color: #53B9FF; font-size: 10px; font-weight: 800; letter-spacing: 1.4px; }
        QLabel#EmptyStateTitle { color: #F3F7FC; font-size: 19px; font-weight: 750; }
        QLabel#ComingSoonTitle { color: #F3F7FC; font-size: 20px; font-weight: 750; }
        QLabel#ComingSoonDescription { color: #9FB1C3; font-size: 12px; }
        QFrame#SidebarDivider { background: #263748; max-height: 1px; border: none; }
        QFrame#Topbar { background: #141F2D; border: 1px solid #293849; border-radius: 12px; }
        QFrame#Card { background: #172535; border: 1px solid #293B4D; border-radius: 12px; }
        QFrame#Card:hover { border-color: #36536D; }
        QFrame#Panel { background: #141F2D; border: 1px solid #293B4D; border-radius: 12px; }
        QFrame#EmptyState { background: #152638; border: 1px solid #29465E; border-radius: 14px; }
        QSplitter::handle:horizontal { background: #263748; width: 5px; margin: 8px 0; }
        QSplitter::handle:horizontal:hover { background: #3A6687; }
        QFrame#MetricAccent { background: #2796DC; border: none; border-radius: 2px; max-height: 3px; }
        QListWidget#Navigation { background: transparent; border: none; outline: none; padding: 5px 0; }
        QListWidget#Navigation::item {
            color: #9FB1C3; padding: 11px 12px; margin: 2px 0;
            border: 1px solid transparent; border-radius: 8px; min-height: 22px;
        }
        QListWidget#Navigation::item:hover { background: #1B2B3B; color: #E6EDF5; }
        QListWidget#Navigation::item:selected {
            background: #173B5B; color: #FFFFFF; border: 1px solid #24577D;
        }
        QListWidget#Navigation:focus { outline: none; }
        QComboBox, QLineEdit, QSpinBox {
            background: #0F1925; border: 1px solid #34495D; border-radius: 8px;
            padding: 9px 11px; color: #E6EDF5; min-height: 20px;
            selection-background-color: #176FA8;
        }
        QComboBox:hover, QLineEdit:hover, QSpinBox:hover { border-color: #45627B; }
        QComboBox:focus, QLineEdit:focus, QSpinBox:focus { border: 1px solid #2796DC; }
        QLineEdit::placeholder { color: #71869A; }
        QComboBox::drop-down { border: none; width: 28px; }
        QComboBox QAbstractItemView {
            background: #172535; color: #E6EDF5; border: 1px solid #34495D;
            selection-background-color: #17466B; outline: none; padding: 4px;
        }
        QPushButton {
            background: #1C2C3C; border: 1px solid #34495D; border-radius: 8px;
            padding: 9px 14px; color: #DCE7F1; font-weight: 650; min-height: 20px;
        }
        QPushButton:hover { background: #263B50; border-color: #49647D; }
        QPushButton:pressed { background: #142536; }
        QPushButton:focus { border: 1px solid #53B9FF; }
        QPushButton#Primary {
            background: #1678B7; border: 1px solid #2796DC; color: #FFFFFF;
            padding-left: 17px; padding-right: 17px;
        }
        QPushButton#Primary:hover { background: #218ACB; border-color: #53B9FF; }
        QPushButton#Primary:pressed { background: #105D91; }
        QPushButton:disabled { color: #65798D; background: #172331; border-color: #293849; }
        QToolButton { background: #1C2C3C; border: 1px solid #34495D; border-radius: 8px; padding: 9px 13px; color: #DCE7F1; font-weight: 650; min-height: 20px; }
        QToolButton:hover { background: #263B50; border-color: #49647D; }
        QToolButton:pressed, QToolButton:checked { background: #173B5B; border-color: #2796DC; }
        QToolButton:focus { border: 1px solid #53B9FF; }
        QMenu { background: #172535; color: #E6EDF5; border: 1px solid #34495D; padding: 5px; }
        QMenu::item { padding: 7px 28px 7px 10px; border-radius: 5px; }
        QMenu::item:selected { background: #17466B; }
        QMenu::separator { height: 1px; background: #34495D; margin: 5px 7px; }
        QTableView {
            background: #121E2B; alternate-background-color: #162433;
            border: 1px solid #293B4D; border-radius: 10px;
            gridline-color: transparent; selection-background-color: #17466B;
            selection-color: #FFFFFF; outline: none;
        }
        QTableView::item { padding: 9px 8px; border: none; }
        QTableView::item:hover { background: #1C3042; }
        QTableView::item:selected { background: #17466B; color: #FFFFFF; }
        QHeaderView { background: #172535; }
        QHeaderView::section {
            background: #172535; color: #91A6BA; padding: 11px 9px;
            border: none; border-bottom: 1px solid #2A3C4E;
            font-size: 10px; font-weight: 750; letter-spacing: .5px;
        }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 3px; }
        QScrollBar::handle:vertical { background: #34495D; min-height: 28px; border-radius: 4px; }
        QScrollBar::handle:vertical:hover { background: #49647D; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 3px; }
        QScrollBar::handle:horizontal { background: #34495D; min-width: 28px; border-radius: 4px; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
        QProgressBar { background: #243548; border: none; border-radius: 3px; height: 5px; }
        QProgressBar::chunk { background: #36A5EA; border-radius: 3px; }
        QToolTip { background: #1B2B3B; color: #F3F7FC; border: 1px solid #405970; padding: 6px 8px; }
    )";
}


QFrame *metricCard(const QString &title, const QString &hint, QLabel **valueLabel)
{
    auto *card = new QFrame;
    card->setObjectName("Card");
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(6);
    auto *accent = new QFrame;
    accent->setObjectName("MetricAccent");
    accent->setFixedSize(34, 3);
    layout->addWidget(accent);
    auto *titleLabel = new QLabel(title);
    titleLabel->setObjectName("MetricTitle");
    auto *value = new QLabel("—");
    value->setObjectName("MetricValue");
    auto *hintLabel = new QLabel(hint);
    hintLabel->setObjectName("MetricHint");
    layout->addWidget(titleLabel);
    layout->addWidget(value);
    layout->addWidget(hintLabel);
    *valueLabel = value;
    return card;
}

QWidget *placeholderPage(const QString &title, const QString &description)
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(16);

    auto *heading = new QLabel(title);
    heading->setObjectName("PageTitle");
    layout->addWidget(heading);

    auto *panel = new QFrame;
    panel->setObjectName("Panel");
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(36, 42, 36, 42);
    panelLayout->setSpacing(12);
    panelLayout->addStretch();

    auto *eyebrow = new QLabel("YOL HARİTASI");
    eyebrow->setObjectName("EmptyStateEyebrow");
    eyebrow->setAlignment(Qt::AlignCenter);
    auto *state = new QLabel("Bu bölüm geliştirme aşamasında");
    state->setObjectName("ComingSoonTitle");
    state->setAlignment(Qt::AlignCenter);
    auto *body = new QLabel(description);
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
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_watcher(new QFutureWatcher<ScanReport>(this))
{
    setWindowTitle("LeoRadar");
    resize(1280, 820);
    setMinimumSize(900, 600);
    setStyleSheet(appStyle());

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Persistent navigation rail.
    auto *sidebar = new QFrame;
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(196);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 18, 16, 16);
    sideLayout->setSpacing(10);
    auto *brandRow = new QWidget;
    auto *brandLayout = new QHBoxLayout(brandRow);
    brandLayout->setContentsMargins(0, 0, 0, 8);
    brandLayout->setSpacing(10);
    auto *brandMark = new QLabel("LR");
    brandMark->setObjectName("BrandMark");
    brandMark->setAlignment(Qt::AlignCenter);
    auto *brand = new QLabel("LeoRadar");
    brand->setObjectName("Brand");
    brandLayout->addWidget(brandMark);
    brandLayout->addWidget(brand);
    brandLayout->addStretch();
    sideLayout->addWidget(brandRow);
    auto *navCaption = new QLabel("ÇALIŞMA ALANI");
    navCaption->setObjectName("Section");
    sideLayout->addWidget(navCaption);

    m_navigation = new QListWidget;
    m_navigation->setObjectName("Navigation");
    m_navigation->setIconSize(QSize(18, 18));
    m_navigation->setSpacing(4);
    m_navigation->setUniformItemSizes(true);
    m_navigation->setAccessibleName("Ana gezinme");
    const QList<QStyle::StandardPixmap> navIcons = {
        QStyle::SP_ComputerIcon, QStyle::SP_FileDialogListView,
        QStyle::SP_DirIcon, QStyle::SP_MediaPlay,
        QStyle::SP_FileDialogContentsView, QStyle::SP_FileDialogInfoView
    };
    const QStringList sections = {"Genel Bakış", "Cihazlar", "Ağ Haritası", "Tarayıcı", "Geçmiş", "Ayarlar"};
    for (qsizetype i = 0; i < sections.size(); ++i) {
        auto *item = new QListWidgetItem(style()->standardIcon(navIcons.at(i)), sections.at(i));
        item->setToolTip(sections.at(i));
        m_navigation->addItem(item);
    }
    m_navigation->setCurrentRow(0);
    m_navigation->setToolTip("Bölümler arasında gezin");
    m_navigation->setAccessibleDescription("Ok tuşlarıyla bölümler arasında gezinebilirsiniz.");
    sideLayout->addWidget(m_navigation, 1);
    auto *version = new QLabel("LEORADAR  ·  0.1.0");
    version->setObjectName("MetricHint");
    sideLayout->addWidget(version);
    root->addWidget(sidebar);

    auto *workspace = new QWidget;
    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(24, 20, 24, 14);
    workspaceLayout->setSpacing(16);

    // Global network context and scan actions.
    auto *topbar = new QFrame;
    topbar->setObjectName("Topbar");
    auto *topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(16, 12, 16, 12);
    topLayout->setSpacing(10);
    auto *networkLabel = new QLabel("AĞ");
    networkLabel->setObjectName("Section");
    m_interfaceCombo = new QComboBox;
    m_interfaceCombo->setMinimumWidth(190);
    m_interfaceCombo->setMinimumHeight(40);
    m_interfaceCombo->setAccessibleName("Taranacak ağ adaptörü");
    m_interfaceCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_interfaceCombo->setMinimumContentsLength(16);
    m_refreshButton = new QPushButton;
    m_refreshButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_refreshButton->setIconSize(QSize(16, 16));
    m_refreshButton->setFixedSize(40, 40);
    m_refreshButton->setToolTip("Ağ arayüzlerini yeniden tara");
    m_refreshButton->setAccessibleName("Ağ arayüzlerini yenile");
    m_refreshButton->setToolTip("Ağ arayüzlerini yenile (F5)");
    m_scanButton = new QPushButton("Taramayı başlat");
    m_scanButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_scanButton->setIconSize(QSize(15, 15));
    m_scanButton->setToolTip("Tarayıcı bölümünde belirlediğiniz IPv4 hedefini tara (Ctrl+Enter)");
    m_scanButton->setObjectName("Primary");
    m_stopButton = new QPushButton("Durdur");
    m_stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    m_stopButton->setEnabled(false);
    topLayout->addWidget(networkLabel);
    topLayout->addWidget(m_interfaceCombo, 1);
    topLayout->addWidget(m_refreshButton);
    topLayout->addSpacing(8);
    topLayout->addWidget(m_scanButton);
    topLayout->addWidget(m_stopButton);
    workspaceLayout->addWidget(topbar);

    m_pages = new QStackedWidget;
    workspaceLayout->addWidget(m_pages, 1);

    // Overview page.
    auto *overview = new QWidget;
    auto *overviewLayout = new QVBoxLayout(overview);
    overviewLayout->setContentsMargins(4, 8, 4, 8);
    overviewLayout->setSpacing(18);
    auto *overviewTitle = new QLabel("Genel Bakış");
    overviewTitle->setObjectName("PageTitle");
    auto *overviewSubtitle = new QLabel("Yerel ağınızın genel durumu ve son keşif özeti.");
    overviewSubtitle->setObjectName("Subtitle");
    overviewLayout->addWidget(overviewTitle);
    overviewLayout->addWidget(overviewSubtitle);

    auto *metrics = new QGridLayout;
    metrics->setSpacing(14);
    metrics->addWidget(metricCard("BULUNAN CİHAZLAR", "Bu taramada bulunan cihazlar", &m_discoveredValue), 0, 0);
    metrics->addWidget(metricCard("ÇEVRİMİÇİ", "ICMP yanıtı alınan cihazlar", &m_onlineValue), 0, 1);
    metrics->addWidget(metricCard("BİLİNMEYEN", "Diğer keşif yöntemleri eklenecek", &m_unknownValue), 0, 2);
    metrics->addWidget(metricCard("AÇIK PORTLAR", "Port taraması henüz etkin değil", &m_portsValue), 0, 3);
    overviewLayout->addLayout(metrics);

    auto *welcome = new QFrame;
    welcome->setObjectName("EmptyState");
    auto *welcomeLayout = new QHBoxLayout(welcome);
    welcomeLayout->setContentsMargins(24, 22, 24, 22);
    welcomeLayout->setSpacing(22);
    auto *welcomeCopy = new QVBoxLayout;
    welcomeCopy->setSpacing(8);
    auto *eyebrow = new QLabel("HIZLI KEŞİF");
    eyebrow->setObjectName("EmptyStateEyebrow");
    auto *welcomeTitle = new QLabel("Ağınızı keşfetmeye hazır mısınız?");
    welcomeTitle->setObjectName("EmptyStateTitle");
    auto *welcomeText = new QLabel("Wi-Fi veya Ethernet adaptörünüzü seçin. LeoRadar yerel IPv4 ağınızı otomatik algılar ve tek tıklamayla taramayı başlatır.");
    welcomeText->setObjectName("Subtitle");
    welcomeText->setWordWrap(true);
    welcomeCopy->addWidget(eyebrow);
    welcomeCopy->addWidget(welcomeTitle);
    welcomeCopy->addWidget(welcomeText);
    auto *heroAction = new QPushButton("Taramayı başlat");
    heroAction->setObjectName("Primary");
    heroAction->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    heroAction->setMinimumWidth(150);
    connect(heroAction, &QPushButton::clicked, this, [this] { m_scanButton->click(); });
    welcomeLayout->addLayout(welcomeCopy, 1);
    welcomeLayout->addWidget(heroAction, 0, Qt::AlignVCenter);
    auto *overviewCards = new QHBoxLayout;
    overviewCards->setSpacing(14);
    overviewCards->addWidget(welcome, 2);

    auto *contextCard = new QFrame;
    contextCard->setObjectName("Panel");
    contextCard->setMinimumWidth(220);
    auto *contextLayout = new QVBoxLayout(contextCard);
    contextLayout->setContentsMargins(18, 18, 18, 18);
    contextLayout->setSpacing(8);
    auto *contextHeading = new QLabel("TARAMA BAĞLAMI");
    contextHeading->setObjectName("Section");
    auto *targetCaption = new QLabel("TARAMA HEDEFİ");
    targetCaption->setObjectName("MetricHint");
    m_targetSummary = new QLabel("Etkin IPv4 adaptörü bekleniyor");
    m_targetSummary->setObjectName("ContextValue");
    m_targetSummary->setWordWrap(true);
    auto *modeCaption = new QLabel("TARAMA MODU");
    modeCaption->setObjectName("MetricHint");
    auto *modeValue = new QLabel("Hızlı tarama · ICMP keşfi");
    modeValue->setObjectName("ContextMode");
    auto *contextDivider = new QFrame;
    contextDivider->setObjectName("SidebarDivider");
    contextDivider->setFixedHeight(1);
    auto *contextHint = new QLabel("Hedefi Tarayıcı bölümünden düzenleyebilir veya adaptör ağına döndürebilirsiniz.");
    contextHint->setObjectName("MetricHint");
    contextHint->setWordWrap(true);
    contextLayout->addWidget(contextHeading);
    contextLayout->addSpacing(4);
    contextLayout->addWidget(targetCaption);
    contextLayout->addWidget(m_targetSummary);
    contextLayout->addSpacing(4);
    contextLayout->addWidget(contextDivider);
    contextLayout->addSpacing(4);
    contextLayout->addWidget(modeCaption);
    contextLayout->addWidget(modeValue);
    contextLayout->addStretch();
    contextLayout->addWidget(contextHint);
    overviewCards->addWidget(contextCard, 1);
    overviewLayout->addLayout(overviewCards);
    overviewLayout->addStretch();
    m_pages->addWidget(overview);

    // Devices page: searchable live table plus contextual details.
    auto *devices = new QWidget;
    auto *devicesLayout = new QVBoxLayout(devices);
    devicesLayout->setContentsMargins(4, 8, 4, 8);
    devicesLayout->setSpacing(14);
    auto *devicesHeading = new QHBoxLayout;
    auto *devicesTitle = new QLabel("Cihazlar");
    devicesTitle->setObjectName("PageTitle");
    m_countLabel = new QLabel("0 cihaz");
    m_countLabel->setObjectName("Subtitle");
    devicesHeading->addWidget(devicesTitle);
    devicesHeading->addStretch();
    devicesHeading->addWidget(m_countLabel);
    devicesLayout->addLayout(devicesHeading);

    auto *filters = new QHBoxLayout;
    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("IP, ana makine adı, MAC veya üretici ara…");
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumHeight(40);
    m_searchEdit->setAccessibleName("Cihazlarda ara");
    m_searchEdit->setToolTip("IP adresi, ana makine adı, MAC veya üreticiye göre filtrele (Ctrl+F)");
    filters->addWidget(m_searchEdit, 1);
    m_statusFilter = new QComboBox;
    m_statusFilter->addItem("Tüm durumlar", "");
    m_statusFilter->addItem("Çevrimiçi", "Çevrimiçi");
    m_statusFilter->setMinimumHeight(40);
    m_statusFilter->setMinimumWidth(150);
    m_statusFilter->setAccessibleName("Cihaz durumuna göre filtrele");
    filters->addWidget(m_statusFilter);

    auto *columnsButton = new QToolButton;
    columnsButton->setText("Sütunlar");
    columnsButton->setToolTip("Tabloda gösterilecek cihaz bilgilerini seç");
    columnsButton->setAccessibleName("Tablo sütunlarını yönet");
    columnsButton->setPopupMode(QToolButton::InstantPopup);
    auto *columnsMenu = new QMenu(columnsButton);
    columnsButton->setMenu(columnsMenu);

    auto *exportButton = new QPushButton("Dışa aktar");
    exportButton->setToolTip("Görünen cihaz listesini UTF-8 CSV olarak kaydet");
    exportButton->setEnabled(false);
    filters->addWidget(columnsButton);
    filters->addWidget(exportButton);
    devicesLayout->addLayout(filters);

    auto *deviceBody = new QHBoxLayout;
    deviceBody->setSpacing(14);
    m_model = new QStandardItemModel(0, 8, this);
    m_model->setHorizontalHeaderLabels({"DURUM", "IP ADRESİ", "ANA MAKİNE ADI", "MAC ADRESİ", "ÜRETİCİ", "GECİKME", "AÇIK PORTLAR", "SERVİSLER"});
    m_proxy = new DeviceFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_table = new QTableView;
    m_table->setModel(m_proxy);
    m_table->setAlternatingRowColors(true);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideMiddle);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->setAccessibleName("Bulunan ağ cihazları");
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    for (int column = 3; column < 8; ++column)
        m_table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::ResizeToContents);

    for (int column = 0; column < m_model->columnCount(); ++column) {
        QAction *action = columnsMenu->addAction(m_model->headerData(column, Qt::Horizontal).toString());
        action->setCheckable(true);
        action->setChecked(true);
        connect(action, &QAction::toggled, m_table, [this, column](bool visible) {
            m_table->setColumnHidden(column, !visible);
        });
    }
    columnsMenu->addSeparator();
    QAction *showAllColumns = columnsMenu->addAction("Tüm sütunları göster");
    connect(showAllColumns, &QAction::triggered, m_table, [this, columnsMenu] {
        for (int column = 0; column < m_model->columnCount(); ++column) {
            m_table->setColumnHidden(column, false);
            if (QAction *action = columnsMenu->actions().value(column, nullptr))
                action->setChecked(true);
        }
    });
    auto *deviceTableStack = new QStackedWidget;
    deviceTableStack->addWidget(m_table);

    auto *deviceEmptyState = new QFrame;
    deviceEmptyState->setObjectName("EmptyState");
    auto *deviceEmptyLayout = new QVBoxLayout(deviceEmptyState);
    deviceEmptyLayout->setContentsMargins(28, 28, 28, 28);
    deviceEmptyLayout->setSpacing(10);
    deviceEmptyLayout->addStretch();
    auto *deviceEmptyEyebrow = new QLabel("CİHAZ KEŞFİ");
    deviceEmptyEyebrow->setObjectName("EmptyStateEyebrow");
    deviceEmptyEyebrow->setAlignment(Qt::AlignCenter);
    auto *deviceEmptyTitle = new QLabel("Henüz cihaz bulunamadı");
    deviceEmptyTitle->setObjectName("EmptyStateTitle");
    deviceEmptyTitle->setAlignment(Qt::AlignCenter);
    auto *deviceEmptyText = new QLabel("Seçili ağ adaptöründe taramayı başlatın. Bulunan cihazlar burada listelenecek.");
    deviceEmptyText->setObjectName("Subtitle");
    deviceEmptyText->setWordWrap(true);
    deviceEmptyText->setAlignment(Qt::AlignCenter);
    deviceEmptyText->setMaximumWidth(420);
    deviceEmptyLayout->addWidget(deviceEmptyEyebrow);
    deviceEmptyLayout->addWidget(deviceEmptyTitle);
    deviceEmptyLayout->addWidget(deviceEmptyText, 0, Qt::AlignHCenter);
    deviceEmptyLayout->addStretch();
    deviceTableStack->addWidget(deviceEmptyState);

    auto *deviceNoResultsState = new QFrame;
    deviceNoResultsState->setObjectName("EmptyState");
    auto *noResultsLayout = new QVBoxLayout(deviceNoResultsState);
    noResultsLayout->setContentsMargins(28, 28, 28, 28);
    noResultsLayout->addStretch();
    auto *noResultsTitle = new QLabel("Eşleşen cihaz bulunamadı");
    noResultsTitle->setObjectName("EmptyStateTitle");
    noResultsTitle->setAlignment(Qt::AlignCenter);
    auto *noResultsText = new QLabel("Arama ifadesini veya durum filtresini değiştirmeyi deneyin.");
    noResultsText->setObjectName("Subtitle");
    noResultsText->setAlignment(Qt::AlignCenter);
    noResultsText->setWordWrap(true);
    noResultsLayout->addWidget(noResultsTitle);
    noResultsLayout->addWidget(noResultsText);
    noResultsLayout->addStretch();
    deviceTableStack->addWidget(deviceNoResultsState);
    deviceTableStack->setCurrentWidget(deviceEmptyState);

    const auto updateDeviceStack = [this, deviceTableStack, deviceEmptyState, deviceNoResultsState] {
        if (m_model->rowCount() == 0)
            deviceTableStack->setCurrentWidget(deviceEmptyState);
        else if (m_proxy->rowCount() == 0)
            deviceTableStack->setCurrentWidget(deviceNoResultsState);
        else
            deviceTableStack->setCurrentWidget(m_table);
    };
    connect(m_model, &QStandardItemModel::rowsInserted, this, updateDeviceStack);
    connect(m_model, &QStandardItemModel::rowsRemoved, this, updateDeviceStack);
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, updateDeviceStack);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, updateDeviceStack);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, updateDeviceStack);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, updateDeviceStack);

    auto *deviceSplitter = new QSplitter(Qt::Horizontal);
    deviceSplitter->setChildrenCollapsible(false);
    deviceSplitter->setHandleWidth(5);
    deviceSplitter->addWidget(deviceTableStack);

    auto *details = new QFrame;
    details->setObjectName("Panel");
    details->setMinimumWidth(220);
    details->setMaximumWidth(270);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(18, 18, 18, 18);
    detailsLayout->setSpacing(8);
    auto *detailsTitle = new QLabel("CİHAZ AYRINTILARI");
    detailsTitle->setObjectName("Section");
    detailsLayout->addWidget(detailsTitle);
    auto addDetail = [detailsLayout](const QString &name, QLabel **value) {
        auto *label = new QLabel(name);
        label->setObjectName("MetricHint");
        *value = new QLabel("—");
        (*value)->setWordWrap(true);
        (*value)->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detailsLayout->addWidget(label);
        detailsLayout->addWidget(*value);
        auto *separator = new QFrame;
        separator->setObjectName("SidebarDivider");
        separator->setFixedHeight(1);
        detailsLayout->addSpacing(3);
        detailsLayout->addWidget(separator);
        detailsLayout->addSpacing(3);
    };
    addDetail("IP ADRESİ", &m_detailIp);
    m_copyIpButton = new QPushButton("IP adresini kopyala");
    m_copyIpButton->setEnabled(false);
    m_copyIpButton->setToolTip("Seçili cihazın IP adresini panoya kopyala");
    detailsLayout->addWidget(m_copyIpButton);
    connect(m_copyIpButton, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_detailIp->text());
        m_statusLabel->setText("IP adresi panoya kopyalandı.");
    });
    addDetail("ANA MAKİNE ADI", &m_detailHostname);
    addDetail("DURUM", &m_detailStatus);
    addDetail("MAC ADRESİ", &m_detailMac);
    addDetail("ÜRETİCİ", &m_detailVendor);
    addDetail("GECİKME", &m_detailLatency);
    detailsLayout->addStretch();
    details->hide();
    const auto updateDetailsVisibility = [this, details] {
        details->setVisible(m_proxy->rowCount() > 0);
    };
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, updateDetailsVisibility);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, updateDetailsVisibility);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, updateDetailsVisibility);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, updateDetailsVisibility);
    deviceSplitter->addWidget(details);
    deviceSplitter->setStretchFactor(0, 4);
    deviceSplitter->setStretchFactor(1, 1);
    deviceSplitter->setSizes({760, 250});
    connect(m_table, &QWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        const QModelIndex proxyIndex = m_table->indexAt(position);
        if (!proxyIndex.isValid())
            return;
        m_table->setCurrentIndex(proxyIndex);
        const int row = m_proxy->mapToSource(proxyIndex).row();
        QMenu menu(this);
        QAction *copyIp = menu.addAction("IP adresini kopyala");
        QAction *copyHostname = menu.addAction("Ana makine adını kopyala");
        QAction *copyRow = menu.addAction("Satır bilgilerini kopyala");
        QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(position));
        if (chosen == copyIp)
            QApplication::clipboard()->setText(m_model->item(row, 1)->text());
        else if (chosen == copyHostname)
            QApplication::clipboard()->setText(m_model->item(row, 2)->text());
        else if (chosen == copyRow) {
            QStringList values;
            for (int column = 0; column < m_model->columnCount(); ++column)
                values.append(m_model->item(row, column)->text());
            QApplication::clipboard()->setText(values.join("\t"));
        }
    });

    connect(exportButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, "Cihaz listesini dışa aktar", "leoradar-devices.csv",
            "CSV dosyası (*.csv)");
        if (path.isEmpty())
            return;

        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, "Dışa aktarma başarısız", file.errorString());
            return;
        }

        QTextStream stream(&file);
        stream.setEncoding(QStringConverter::Utf8);
        stream << QChar(0xFEFF);
        QStringList headers;
        QList<int> visibleColumns;
        for (int column = 0; column < m_model->columnCount(); ++column) {
            if (m_table->isColumnHidden(column))
                continue;
            visibleColumns.append(column);
            headers.append(csvField(m_model->headerData(column, Qt::Horizontal).toString()));
        }
        stream << headers.join(",") << '\n';
        for (int row = 0; row < m_proxy->rowCount(); ++row) {
            const int sourceRow = m_proxy->mapToSource(m_proxy->index(row, 0)).row();
            QStringList fields;
            for (const int column : visibleColumns)
                fields.append(csvField(m_model->item(sourceRow, column)->text()));
            stream << fields.join(",") << '\n';
        }
        stream.flush();
        if (!file.commit()) {
            QMessageBox::warning(this, "Dışa aktarma başarısız", file.errorString());
            return;
        }
        m_statusLabel->setText(QString("%1 cihaz CSV dosyasına aktarıldı.").arg(m_proxy->rowCount()));
    });

    const auto updateExportAvailability = [this, exportButton] {
        exportButton->setEnabled(m_proxy->rowCount() > 0);
    };
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, updateExportAvailability);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, updateExportAvailability);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, updateExportAvailability);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, updateExportAvailability);

    deviceBody->addWidget(deviceSplitter, 1);
    devicesLayout->addLayout(deviceBody, 1);
    m_pages->addWidget(devices);

    m_pages->addWidget(placeholderPage("Ağ Haritası",
        "Cihaz topolojisi, gerçek keşif verisi ve doğrulanmış gateway bilgisi hazır olduğunda eklenecek."));
    auto *scannerPage = new QWidget;
    auto *scannerLayout = new QVBoxLayout(scannerPage);
    scannerLayout->setContentsMargins(4, 8, 4, 8);
    scannerLayout->setSpacing(12);

    auto *scannerTitle = new QLabel("Tarayıcı");
    scannerTitle->setObjectName("PageTitle");
    auto *scannerSubtitle = new QLabel("Hedef ağı ve tarama hassasiyetini ihtiyacınıza göre ayarlayın.");
    scannerSubtitle->setObjectName("Subtitle");
    scannerLayout->addWidget(scannerTitle);
    scannerLayout->addWidget(scannerSubtitle);

    auto *scannerCard = new QFrame;
    scannerCard->setObjectName("Panel");
    scannerCard->setMaximumWidth(760);
    auto *scannerCardLayout = new QVBoxLayout(scannerCard);
    scannerCardLayout->setContentsMargins(22, 22, 22, 22);
    scannerCardLayout->setSpacing(16);

    auto *scannerSection = new QLabel("TARAMA HEDEFİ VE DAVRANIŞI");
    scannerSection->setObjectName("Section");
    scannerCardLayout->addWidget(scannerSection);

    auto *scannerForm = new QGridLayout;
    scannerForm->setHorizontalSpacing(14);
    scannerForm->setVerticalSpacing(8);

    auto *targetLabel = new QLabel("IPv4 ağ aralığı");
    targetLabel->setObjectName("ContextValue");
    m_targetEdit = new QLineEdit;
    m_targetEdit->setPlaceholderText("192.168.1.0/24");
    m_targetEdit->setClearButtonEnabled(true);
    m_targetEdit->setMinimumHeight(42);
    m_targetEdit->setAccessibleName("Taranacak IPv4 CIDR aralığı");
    targetLabel->setBuddy(m_targetEdit);
    auto *targetHint = new QLabel("CIDR biçimi kullanın (/20–/30). Özel hedeflerde ağ rotasını işletim sistemi seçer.");
    targetHint->setObjectName("MetricHint");
    targetHint->setWordWrap(true);
    scannerForm->addWidget(targetLabel, 0, 0);
    scannerForm->addWidget(m_targetEdit, 0, 1);
    scannerForm->addWidget(targetHint, 1, 1);

    auto *timeoutLabel = new QLabel("Yanıt zaman aşımı");
    timeoutLabel->setObjectName("ContextValue");
    m_timeoutSpinBox = new QSpinBox;
    m_timeoutSpinBox->setRange(NetworkScanner::MinimumTimeoutMs, NetworkScanner::MaximumTimeoutMs);
    m_timeoutSpinBox->setSingleStep(100);
    m_timeoutSpinBox->setValue(1000);
    m_timeoutSpinBox->setSuffix(" ms");
    m_timeoutSpinBox->setMinimumHeight(42);
    m_timeoutSpinBox->setAccessibleName("Ping yanıt zaman aşımı");
    timeoutLabel->setBuddy(m_timeoutSpinBox);
    auto *timeoutHint = new QLabel("Daha yüksek değerler yavaş yanıt veren cihazları yakalayabilir; tarama süresini uzatır.");
    timeoutHint->setObjectName("MetricHint");
    timeoutHint->setWordWrap(true);
    scannerForm->addWidget(timeoutLabel, 2, 0);
    scannerForm->addWidget(m_timeoutSpinBox, 2, 1);
    scannerForm->addWidget(timeoutHint, 3, 1);

    scannerForm->setColumnStretch(1, 1);
    scannerCardLayout->addLayout(scannerForm);

    auto *scannerActions = new QHBoxLayout;
    auto *useAdapterButton = new QPushButton("Etkin adaptörün ağını kullan");
    useAdapterButton->setToolTip("Hedef alanını seçili ağ adaptörünün IPv4 ağına geri döndür");
    scannerActions->addWidget(useAdapterButton);
    scannerActions->addStretch();
    auto *advancedScanButton = new QPushButton("Bu ayarlarla tara");
    advancedScanButton->setObjectName("Primary");
    advancedScanButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    connect(advancedScanButton, &QPushButton::clicked, m_scanButton, &QPushButton::click);
    scannerActions->addWidget(advancedScanButton);
    scannerCardLayout->addLayout(scannerActions);

    connect(useAdapterButton, &QPushButton::clicked, this, [this] {
        m_targetEdit->setProperty("customTarget", false);
        m_targetEdit->setText(selectedInterfaceCidr());
    });
    connect(m_targetEdit, &QLineEdit::textEdited, this, [this] {
        m_targetEdit->setProperty("customTarget", true);
    });
    connect(m_targetEdit, &QLineEdit::textChanged, this, [this](const QString &target) {
        if (m_targetSummary)
            m_targetSummary->setText(target.trimmed().isEmpty()
                ? "Hedef ağ belirtilmedi" : target.trimmed());
        m_scanButton->setEnabled(!target.trimmed().isEmpty());
    });

    scannerLayout->addWidget(scannerCard, 0, Qt::AlignLeft);
    scannerLayout->addStretch();
    m_pages->addWidget(scannerPage);
    m_pages->addWidget(placeholderPage("Geçmiş",
        "Tarama geçmişi, yerel kayıt altyapısı ve sonuçları yeniden açma desteği tamamlandığında etkinleştirilecek."));
    m_pages->addWidget(placeholderPage("Ayarlar",
        "Varsayılan tarama ayarları, zaman aşımı, eşzamanlılık ve dışa aktarma tercihleri ilgili özellikler bağlandığında burada sunulacak."));

    auto *footer = new QWidget;
    auto *footerLayout = new QVBoxLayout(footer);
    footerLayout->setContentsMargins(0, 0, 0, 0);
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 1);
    m_progress->setValue(0);
    m_progress->hide();
    m_statusLabel = new QLabel("Hazır · Yalnızca seçtiğiniz IPv4 ağı taranır.");
    m_statusLabel->setObjectName("StatusFooter");
    m_statusLabel->setAccessibleName("Tarama durumu");
    footerLayout->addWidget(m_progress);
    footerLayout->addWidget(m_statusLabel);
    workspaceLayout->addWidget(footer);
    root->addWidget(workspace, 1);
    setCentralWidget(central);

    connect(m_navigation, &QListWidget::currentRowChanged, this, &MainWindow::navigateTo);
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::detectNetwork);
    auto *refreshShortcut = new QShortcut(QKeySequence::Refresh, this);
    refreshShortcut->setContext(Qt::WindowShortcut);
    connect(refreshShortcut, &QShortcut::activated, this, &MainWindow::detectNetwork);
    auto *searchShortcut = new QShortcut(QKeySequence::Find, this);
    searchShortcut->setContext(Qt::WindowShortcut);
    connect(searchShortcut, &QShortcut::activated, this, [this] { m_searchEdit->setFocus(); });
    auto *scanShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
    scanShortcut->setContext(Qt::WindowShortcut);
    connect(scanShortcut, &QShortcut::activated, m_scanButton, &QPushButton::click);
    connect(m_scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::stopScan);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_proxy->setSearchText(text);
        updateDeviceCount();
    });
    connect(m_statusFilter, &QComboBox::currentIndexChanged, this, [this] {
        m_proxy->setStatusFilter(m_statusFilter->currentData().toString());
        updateDeviceCount();
    });
    connect(m_model, &QStandardItemModel::rowsInserted, this, [this] { updateDeviceCount(); });
    connect(m_model, &QStandardItemModel::rowsRemoved, this, [this] { updateDeviceCount(); });
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, [this] { updateDeviceCount(); });
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, [this] { updateDeviceCount(); });
    connect(m_proxy, &QAbstractItemModel::modelReset, this, [this] { updateDeviceCount(); });
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, [this] { updateDeviceCount(); });
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this] { updateDeviceDetails(); });
    connect(m_watcher, &QFutureWatcher<ScanReport>::finished,
            this, &MainWindow::handleScanFinished);
    connect(m_interfaceCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (m_interfaceCombo->currentIndex() >= 0) {
            if (m_targetEdit && !m_targetEdit->property("customTarget").toBool())
                m_targetEdit->setText(m_interfaceCombo->currentData().toString());
            m_statusLabel->setText("Seçili ağ arayüzü: " + m_interfaceCombo->currentText());
            if (m_targetSummary)
                m_targetSummary->setText(m_targetEdit
                    ? m_targetEdit->text().trimmed() : m_interfaceCombo->currentText());
        }
    });

    detectNetwork();
}

MainWindow::~MainWindow()
{
    m_cancelRequested = true;
    if (m_watcher->isRunning())
        m_watcher->waitForFinished();
}

QString MainWindow::selectedInterfaceCidr() const
{
    return m_interfaceCombo->currentData().toString();
}

void MainWindow::navigateTo(int page)
{
    if (page >= 0 && page < m_pages->count())
        m_pages->setCurrentIndex(page);
}

void MainWindow::detectNetwork()
{
    const QString previousInterface = m_interfaceCombo->currentData(Qt::UserRole + 1).toString();
    m_interfaceCombo->clear();

    const QVector<NetworkInterfaceInfo> interfaces =
        NetworkInterfaceDiscovery::activeIpv4Interfaces();
    for (const NetworkInterfaceInfo &interfaceInfo : interfaces) {
        m_interfaceCombo->addItem(interfaceInfo.displayLabel(), interfaceInfo.cidr());
        m_interfaceCombo->setItemData(m_interfaceCombo->count() - 1,
                                      interfaceInfo.stableId(), Qt::UserRole + 1);
        m_interfaceCombo->setItemData(m_interfaceCombo->count() - 1,
                                      interfaceInfo.interfaceIndex, Qt::UserRole + 2);
    }

    for (int i = 0; i < m_interfaceCombo->count(); ++i) {
        if (m_interfaceCombo->itemData(i, Qt::UserRole + 1).toString() == previousInterface) {
            m_interfaceCombo->setCurrentIndex(i);
            break;
        }
    }

    const bool hasNetwork = m_interfaceCombo->count() > 0;
    if (m_targetEdit && !m_targetEdit->property("customTarget").toBool()) {
        m_targetEdit->setText(hasNetwork
            ? m_interfaceCombo->currentData().toString() : QString());
    }
    const bool hasTarget = m_targetEdit && !m_targetEdit->text().trimmed().isEmpty();
    m_scanButton->setEnabled(hasTarget);
    if (m_targetSummary) {
        m_targetSummary->setText(hasTarget
            ? m_targetEdit->text().trimmed()
            : "Desteklenen aktif IPv4 arayüzü bulunamadı");
    }
    m_statusLabel->setText(hasNetwork
        ? QString("%1 desteklenen IPv4 ağ arayüzü bulundu. Tarama için hazır.")
              .arg(m_interfaceCombo->count())
        : "Desteklenen aktif IPv4 arayüzü bulunamadı. Şu anda /20–/30 ağları destekleniyor.");
}

void MainWindow::startScan()
{
    const QString targetCidr = m_targetEdit
        ? m_targetEdit->text().trimmed() : selectedInterfaceCidr();
    if (targetCidr.isEmpty()) {
        QMessageBox::warning(this, "Tarama hedefi eksik",
                             "Bir ağ adaptörü seçin veya Tarayıcı bölümüne IPv4 CIDR hedefi girin.");
        return;
    }

    QString error;
    ScanRequest request;
    if (!NetworkScanner::parseCidr(targetCidr, request, error)) {
        QMessageBox::warning(this, "Geçersiz tarama hedefi", error);
        return;
    }
    if (m_timeoutSpinBox)
        request.timeoutMs = m_timeoutSpinBox->value();
    request.interfaceIndex = m_interfaceCombo->currentData(Qt::UserRole + 2).toInt();
    if (!NetworkScanner::validateRequest(request, error)) {
        QMessageBox::warning(this, "Geçersiz tarama ayarı", error);
        return;
    }

    if (!NetworkScanner::validateEnvironment(error)) {
        QMessageBox::critical(this, "Tarama bileşeni bulunamadı", error);
        m_statusLabel->setText("Tarama başlatılamadı: ping komutu bulunamadı.");
        return;
    }

    m_deviceRegistry.clear();
    m_model->removeRows(0, m_model->rowCount());
    updateDeviceCount();
    m_portsValue->setText("—");
    m_cancelRequested = false;
    const quint64 scanGeneration = ++m_scanGeneration;
    m_statusLabel->setText("Ağ taranıyor: " + targetCidr);
    m_progress->setRange(0, 0);
    m_progress->show();
    setScanning(true);

    m_watcher->setFuture(QtConcurrent::run([this, request, scanGeneration] {
        ScanReport report = NetworkScanner::scan(
            request,
            [this] { return m_cancelRequested.load(); },
            [this, scanGeneration](const ScanResult &result) {
                QMetaObject::invokeMethod(this, [this, result, scanGeneration] {
                    if (scanGeneration != m_scanGeneration)
                        return;
                    addResult(result);
                    updateDeviceCount();

                    const QString ip = result.ip;
                    QHostInfo::lookupHost(ip, this, [this, ip, scanGeneration](const QHostInfo &info) {
                        if (scanGeneration != m_scanGeneration
                            || info.error() != QHostInfo::NoError
                            || info.hostName() == ip)
                            return;
                        addResult({ip, info.hostName(), "Çevrimiçi"},
                                  DiscoveryMethod::ReverseDns);
                    });
                }, Qt::QueuedConnection);
            },
            {},
            [this, scanGeneration](quint32 completed, quint32 total) {
                QMetaObject::invokeMethod(this, [this, scanGeneration, completed, total] {
                    if (scanGeneration != m_scanGeneration || m_cancelRequested.load())
                        return;
                    m_progress->setRange(0, static_cast<int>(total));
                    m_progress->setValue(static_cast<int>(completed));
                    m_statusLabel->setText(
                        QString("Tarama sürüyor · %1/%2 hedef kontrol edildi · %3 cihaz bulundu")
                            .arg(completed).arg(total).arg(m_model->rowCount()));
                }, Qt::QueuedConnection);
            });
        if (!report.cancelled && report.error.isEmpty()) {
            const NeighborTableReport neighbors = NeighborTableReader::read(request);
            report.neighborObservations = neighbors.observations;
            report.neighborError = neighbors.error;
        }
        return report;
    }));
    navigateTo(1);
    m_navigation->setCurrentRow(1);
}

void MainWindow::stopScan()
{
    m_cancelRequested = true;
    m_stopButton->setEnabled(false);
    m_statusLabel->setText("Tarama durduruluyor…");
}

void MainWindow::handleScanFinished()
{
    const ScanReport report = m_watcher->result();
    for (const ScanResult &result : report.results) {
        if (m_model->findItems(result.ip, Qt::MatchExactly, 1).isEmpty())
            addResult(result);
    }

    for (const DeviceObservation &observation : report.neighborObservations)
        addObservation(observation);

    const int count = m_model->rowCount();
    updateDeviceCount();
    const QString progressSummary = QString("%1/%2 hedef kontrol edildi")
        .arg(report.completedTargets).arg(report.totalTargets);

    if (!report.error.isEmpty()) {
        m_statusLabel->setText(count > 0
            ? QString("Tarama kısmen tamamlandı · %1 cihaz bulundu · %2. %3")
                  .arg(count).arg(progressSummary, report.error)
            : QString("Tarama başarısız · %1. %2").arg(progressSummary, report.error));
    } else if (m_cancelRequested || report.cancelled) {
        m_statusLabel->setText("Tarama kullanıcı tarafından durduruldu · " + progressSummary + ".");
    } else {
        m_statusLabel->setText(count == 0
            ? QString("Tarama tamamlandı · %1. Yanıt veren cihaz bulunamadı; güvenlik duvarları ICMP yanıtlarını engelliyor olabilir.")
                  .arg(progressSummary)
            : QString("Tarama tamamlandı · %1 yanıt veren cihaz bulundu · %2.")
                  .arg(count).arg(progressSummary));
    }
    if (!report.neighborError.isEmpty())
        m_statusLabel->setText(m_statusLabel->text() + " MAC bilgisi alınamadı: " + report.neighborError);
    m_progress->hide();
    setScanning(false);
}

void MainWindow::addResult(const ScanResult &result, DiscoveryMethod method)
{
    QHostAddress address;
    if (!address.setAddress(result.ip)
        || address.protocol() != QAbstractSocket::IPv4Protocol)
        return;

    DeviceObservation observation;
    observation.address = address;
    observation.method = method;
    observation.hostname = result.hostname;
    observation.latencyMs = result.latencyMs;
    observation.reachable = result.status == "Çevrimiçi";
    addObservation(observation);
}

void MainWindow::addObservation(const DeviceObservation &observation)
{
    const QHostAddress address = observation.address;
    if (address.protocol() != QAbstractSocket::IPv4Protocol)
        return;

    const QString ip = address.toString();
    QString error;
    if (!m_deviceRegistry.merge(observation, error))
        return;

    const Device *device = m_deviceRegistry.find(address);
    if (!device)
        return;

    const QString status = device->reachability == DeviceReachability::Reachable
        ? "Çevrimiçi" : "Bilinmiyor";
    const QString hostname = device->hostname.isEmpty() ? "—" : device->hostname;
    const QString macAddress = device->macAddress.isEmpty() ? "—" : device->macAddress;
    const QString vendor = device->vendor.isEmpty() ? "—" : device->vendor;
    const QString latency = device->latencyMs
        ? QString("%1 ms").arg(*device->latencyMs, 0, 'f', 1) : "—";

    const auto existing = m_model->findItems(ip, Qt::MatchExactly, 1);
    if (!existing.isEmpty()) {
        const int row = existing.constFirst()->row();
        m_model->item(row, 0)->setText(status);
        m_model->item(row, 2)->setText(hostname);
        m_model->item(row, 3)->setText(macAddress);
        m_model->item(row, 4)->setText(vendor);
        m_model->item(row, 5)->setText(latency);
        m_model->item(row, 0)->setForeground(
            QBrush(QColor(device->reachability == DeviceReachability::Reachable
                              ? "#65D9A0" : "#A7B8C9")));
        if (m_table->selectionModel()->currentIndex().isValid())
            updateDeviceDetails();
        return;
    }

    auto *statusItem = new QStandardItem(status);
    statusItem->setForeground(
        QBrush(QColor(device->reachability == DeviceReachability::Reachable
                          ? "#65D9A0" : "#A7B8C9")));
    auto *ipItem = new QStandardItem(ip);
    ipItem->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_model->appendRow({
        statusItem,
        ipItem,
        new QStandardItem(hostname),
        new QStandardItem(macAddress),
        new QStandardItem(vendor),
        new QStandardItem(latency),
        new QStandardItem("—"),
        new QStandardItem("—")
    });

    if (!m_table->currentIndex().isValid() && m_proxy->rowCount() > 0) {
        const QModelIndex first = m_proxy->index(0, 0);
        m_table->setCurrentIndex(first);
        m_table->selectRow(first.row());
    }
}

void MainWindow::updateDeviceCount()
{
    updateDeviceMetrics();
    const int total = m_model->rowCount();
    const int visible = m_proxy->rowCount();
    m_countLabel->setText(total == visible
        ? QString("%1 cihaz").arg(total)
        : QString("%1 / %2 cihaz").arg(visible).arg(total));

    if (!m_table->currentIndex().isValid() && visible > 0) {
        const QModelIndex first = m_proxy->index(0, 0);
        m_table->setCurrentIndex(first);
        m_table->selectRow(first.row());
    }
}

void MainWindow::updateDeviceMetrics()
{
    const QVector<Device> devices = m_deviceRegistry.snapshot();
    int online = 0;
    int unknown = 0;
    for (const Device &device : devices) {
        if (device.reachability == DeviceReachability::Reachable)
            ++online;
        else
            ++unknown;
    }

    m_discoveredValue->setText(QString::number(devices.size()));
    m_onlineValue->setText(QString::number(online));
    m_unknownValue->setText(QString::number(unknown));
}

void MainWindow::updateDeviceDetails()
{
    const QModelIndex proxyIndex = m_table->currentIndex();
    if (!proxyIndex.isValid()) {
        m_detailIp->setText("—");
        m_detailHostname->setText("—");
        m_detailStatus->setText("—");
        m_detailMac->setText("—");
        m_detailVendor->setText("—");
        m_detailLatency->setText("—");
        m_copyIpButton->setEnabled(false);
        return;
    }

    const int row = m_proxy->mapToSource(proxyIndex).row();
    m_detailStatus->setText(m_model->item(row, 0)->text());
    m_detailIp->setText(m_model->item(row, 1)->text());
    m_copyIpButton->setEnabled(!m_detailIp->text().isEmpty() && m_detailIp->text() != "—");
    m_detailHostname->setText(m_model->item(row, 2)->text());
    m_detailMac->setText(m_model->item(row, 3)->text());
    m_detailVendor->setText(m_model->item(row, 4)->text());
    m_detailLatency->setText(m_model->item(row, 5)->text());
}

void MainWindow::setScanning(bool scanning)
{
    const bool canScan = m_targetEdit
        ? !m_targetEdit->text().trimmed().isEmpty()
        : (m_interfaceCombo && m_interfaceCombo->count() > 0);
    m_scanButton->setEnabled(!scanning && canScan);
    m_scanButton->setText(scanning ? "Tarama sürüyor…" : "Taramayı başlat");
    m_stopButton->setEnabled(scanning);
    m_interfaceCombo->setEnabled(!scanning);
    m_refreshButton->setEnabled(!scanning);
    if (m_targetEdit)
        m_targetEdit->setEnabled(!scanning);
    if (m_timeoutSpinBox)
        m_timeoutSpinBox->setEnabled(!scanning);
}
