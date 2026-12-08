#include "devices_page.h"
#include <QCoreApplication>
#include <QLocale>
#include "device_filter_proxy_model.h"
#include "device_details_widget.h"
#include "design_tokens.h"
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QStandardItem>
#include <QStringList>
#include <QComboBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFrame>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStringConverter>
#include <QStyledItemDelegate>
#include <QTextStream>
#include <QTableView>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace {
using namespace DeviceModelRole;

class DeviceStatusDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!index.data(DeviceOnlineRole).toBool() || index.data(DeviceMissedRole).toBool())
            return;

        // The table's QSS base is light in Light Gold and dark in Dark Gold.
        using Palette = DesignTokens::Palette;
        const auto palette = option->palette.color(QPalette::Base).lightness() >= 128
            ? Palette::Light : Palette::Dark;
        option->palette.setColor(QPalette::Text, DesignTokens::successColor(palette));
    }
};

QString csvField(QString value)
{
    // A network-controlled hostname/vendor must not become a spreadsheet formula.
    const auto trimmed=value.trimmed();
    if (!value.isEmpty() && (value.front()==QLatin1Char('\t') || value.front()==QLatin1Char('\r')
        || value.front()==QLatin1Char('\n') || (!trimmed.isEmpty()
        && QStringLiteral("=+-@").contains(trimmed.front()))))
        value.prepend(QLatin1Char('\''));
    value.replace('"', "\"\"");
    return "\"" + value + "\"";
}
QWidget *emptyState(const QString &titleText, const QString &description, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName("EmptyState");
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(28, 28, 28, 28);
    layout->addStretch();
    auto *title = new QLabel(titleText, frame);
    title->setObjectName("EmptyStateTitle");
    title->setAlignment(Qt::AlignCenter);
    auto *text = new QLabel(description, frame);
    text->setObjectName("Subtitle");
    text->setWordWrap(true);
    text->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    layout->addWidget(text);
    layout->addStretch();
    return frame;
}
}

DevicesPage::DevicesPage(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(14);
    auto *heading = new QHBoxLayout;
    auto *title = new QLabel(QCoreApplication::translate("LeoRadar", "Cihazlar"), this);
    title->setObjectName("PageTitle");
    m_countLabel = new QLabel(QCoreApplication::translate("LeoRadar", "0 cihaz"), this);
    m_countLabel->setObjectName("Subtitle");
    heading->addWidget(title); heading->addStretch(); heading->addWidget(m_countLabel);
    layout->addLayout(heading);

    auto *filters = new QHBoxLayout;
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QCoreApplication::translate("LeoRadar", "IP, ana makine adı, MAC veya üretici ara…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumHeight(40);
    m_searchEdit->setAccessibleName(QCoreApplication::translate("LeoRadar", "Cihazlarda ara"));
    m_searchEdit->setToolTip(QCoreApplication::translate("LeoRadar", "IP adresi, ana makine adı, MAC veya üreticiye göre filtrele (Ctrl+F)"));
    filters->addWidget(m_searchEdit, 1);
    m_statusFilter = new QComboBox(this);
    m_statusFilter->addItem(QCoreApplication::translate("LeoRadar", "Tüm durumlar"), "");
    m_statusFilter->addItem(QCoreApplication::translate("LeoRadar", "Çevrimiçi"), QStringLiteral("Çevrimiçi"));
    m_statusFilter->addItem(QCoreApplication::translate("LeoRadar", "Bilinmiyor"), QStringLiteral("Bilinmiyor"));
    m_statusFilter->addItem(QCoreApplication::translate("LeoRadar", "Son turda görülmedi"), QStringLiteral("Son turda görülmedi"));
    m_statusFilter->setMinimumHeight(40);
    m_statusFilter->setMinimumWidth(150);
    m_statusFilter->setAccessibleName(QCoreApplication::translate("LeoRadar", "Cihaz durumuna göre filtrele"));
    filters->addWidget(m_statusFilter);

    auto *columnsButton = new QToolButton(this);
    columnsButton->setText(QCoreApplication::translate("LeoRadar", "Sütunlar"));
    columnsButton->setToolTip(QCoreApplication::translate("LeoRadar", "Tabloda gösterilecek cihaz bilgilerini seç"));
    columnsButton->setAccessibleName(QCoreApplication::translate("LeoRadar", "Tablo sütunlarını yönet"));
    columnsButton->setPopupMode(QToolButton::InstantPopup);
    auto *columnsMenu = new QMenu(columnsButton);
    columnsButton->setMenu(columnsMenu);
    auto *exportButton = new QPushButton(QCoreApplication::translate("LeoRadar", "Dışa aktar"), this);
    exportButton->setToolTip(QCoreApplication::translate("LeoRadar", "Görünen cihaz listesini UTF-8 CSV olarak kaydet"));
    exportButton->setEnabled(false);
    filters->addWidget(columnsButton); filters->addWidget(exportButton);
    layout->addLayout(filters);

    m_model = new QStandardItemModel(0, 8, this);
    m_model->setHorizontalHeaderLabels({QCoreApplication::translate("LeoRadar", "DURUM"), QCoreApplication::translate("LeoRadar", "IP ADRESİ"), QCoreApplication::translate("LeoRadar", "ANA MAKİNE ADI"), QCoreApplication::translate("LeoRadar", "MAC ADRESİ"), QCoreApplication::translate("LeoRadar", "ÜRETİCİ"), QCoreApplication::translate("LeoRadar", "GECİKME"), QCoreApplication::translate("LeoRadar", "AÇIK PORTLAR"), QCoreApplication::translate("LeoRadar", "SERVİSLER")});
    m_proxy = new DeviceFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_table = new QTableView(this);
    m_table->setModel(m_proxy);
    m_table->setItemDelegateForColumn(0, new DeviceStatusDelegate(m_table));
    m_table->setAlternatingRowColors(true);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideMiddle);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->setAccessibleName(QCoreApplication::translate("LeoRadar", "Bulunan ağ cihazları"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(1, Qt::AscendingOrder);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    auto *header = m_table->horizontalHeader();
    header->setSectionResizeMode(2, QHeaderView::Interactive);
    header->resizeSection(2, header->sectionSizeHint(2));
    for (int c=3; c<8; ++c) m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    for (int c=0; c<m_model->columnCount(); ++c) {
        auto *action = columnsMenu->addAction(m_model->headerData(c, Qt::Horizontal).toString());
        action->setCheckable(true); action->setChecked(true);
        connect(action, &QAction::toggled, m_table, [this,c](bool visible){m_table->setColumnHidden(c,!visible);});
    }
    columnsMenu->addSeparator();
    auto *showAll = columnsMenu->addAction(QCoreApplication::translate("LeoRadar", "Tüm sütunları göster"));
    connect(showAll, &QAction::triggered, m_table, [this,columnsMenu]{
        for(int c=0;c<m_model->columnCount();++c){m_table->setColumnHidden(c,false); if(auto *a=columnsMenu->actions().value(c,nullptr)) a->setChecked(true);}
    });

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_table);
    m_empty = emptyState(QCoreApplication::translate("LeoRadar", "Henüz cihaz bulunamadı"),QCoreApplication::translate("LeoRadar", "Seçili ağ adaptöründe taramayı başlatın. Bulunan cihazlar burada listelenecek."),m_stack);
    m_noResults = emptyState(QCoreApplication::translate("LeoRadar", "Eşleşen cihaz bulunamadı"),QCoreApplication::translate("LeoRadar", "Arama ifadesini veya durum filtresini değiştirmeyi deneyin."),m_stack);
    m_stack->addWidget(m_empty); m_stack->addWidget(m_noResults);

    auto *splitter = new QSplitter(Qt::Horizontal,this);
    splitter->setChildrenCollapsible(false); splitter->setHandleWidth(5);
    splitter->addWidget(m_stack);
    auto *panel = new QFrame(this);
    panel->setObjectName("Panel"); panel->setMinimumWidth(280); panel->setMaximumWidth(360);
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(18,18,18,18); panelLayout->setSpacing(8);
    auto *detailsTitle = new QLabel(QCoreApplication::translate("LeoRadar", "CİHAZ AYRINTILARI"),panel);
    detailsTitle->setObjectName("Section"); panelLayout->addWidget(detailsTitle);
    m_details = new DeviceDetailsWidget(panel); panelLayout->addWidget(m_details,1); panelLayout->addStretch();
    panel->hide(); splitter->addWidget(panel); splitter->setStretchFactor(0,4); splitter->setStretchFactor(1,1); splitter->setSizes({700,320});
    layout->addWidget(splitter,1);

    connect(m_details->copyIpButton(), &QPushButton::clicked, this, [this]{
        if(!m_details->ipAddress().isEmpty()) emit deviceCopied(m_details->ipAddress());
    });
    connect(m_table, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos){
        const auto proxyIndex=m_table->indexAt(pos); if(!proxyIndex.isValid()) return;
        m_table->setCurrentIndex(proxyIndex);
        const int row=m_proxy->mapToSource(proxyIndex).row();
        QMenu menu(this);
        auto *ip=menu.addAction(QCoreApplication::translate("LeoRadar", "IP adresini kopyala"));
        auto *host=menu.addAction(QCoreApplication::translate("LeoRadar", "Ana makine adını kopyala"));
        auto *all=menu.addAction(QCoreApplication::translate("LeoRadar", "Satır bilgilerini kopyala"));
        auto *chosen=menu.exec(m_table->viewport()->mapToGlobal(pos));
        if(chosen==ip) QApplication::clipboard()->setText(m_model->item(row,1)->text());
        else if(chosen==host) QApplication::clipboard()->setText(m_model->item(row,2)->text());
        else if(chosen==all){QStringList v; for(int c=0;c<m_model->columnCount();++c)v<<m_model->item(row,c)->text(); QApplication::clipboard()->setText(v.join("\t"));}
    });
    connect(exportButton,&QPushButton::clicked,this,[this]{
        const QString path=QFileDialog::getSaveFileName(this,QCoreApplication::translate("LeoRadar", "Cihaz listesini dışa aktar"),"leoradar-devices.csv",QCoreApplication::translate("LeoRadar", "CSV dosyası (*.csv)"));
        if(path.isEmpty())return;
        QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly|QIODevice::Text)){QMessageBox::warning(this,QCoreApplication::translate("LeoRadar", "Dışa aktarma başarısız"),file.errorString());return;}
        QTextStream stream(&file); stream.setEncoding(QStringConverter::Utf8); stream<<QChar(0xFEFF);
        QStringList headers; QList<int> visible;
        for(int c=0;c<m_model->columnCount();++c)if(!m_table->isColumnHidden(c)){visible<<c;headers<<csvField(m_model->headerData(c,Qt::Horizontal).toString());}
        stream<<headers.join(",")<<'\n';
        for(int r=0;r<m_proxy->rowCount();++r){const int sr=m_proxy->mapToSource(m_proxy->index(r,0)).row();QStringList fields;for(int c:visible)fields<<csvField(m_model->item(sr,c)->text());stream<<fields.join(",")<<'\n';}
        stream.flush(); if(!file.commit()){QMessageBox::warning(this,QCoreApplication::translate("LeoRadar", "Dışa aktarma başarısız"),file.errorString());return;}
        emit statusMessageRequested(QString(QCoreApplication::translate("LeoRadar", "%1 cihaz CSV dosyasına aktarıldı.")).arg(m_proxy->rowCount()));
    });
    const auto refresh=[this,panel,exportButton]{
        if(m_model->rowCount()==0)m_stack->setCurrentWidget(m_empty);
        else if(m_proxy->rowCount()==0)m_stack->setCurrentWidget(m_noResults);
        else m_stack->setCurrentWidget(m_table);
        panel->setVisible(m_proxy->rowCount()>0);
        exportButton->setEnabled(m_proxy->rowCount()>0);
        updateCount();
    };
    connect(m_model,&QAbstractItemModel::rowsInserted,this,refresh);
    connect(m_model,&QAbstractItemModel::rowsRemoved,this,refresh);
    connect(m_proxy,&QAbstractItemModel::rowsInserted,this,refresh);
    connect(m_proxy,&QAbstractItemModel::rowsRemoved,this,refresh);
    connect(m_proxy,&QAbstractItemModel::modelReset,this,refresh);
    connect(m_proxy,&QAbstractItemModel::layoutChanged,this,refresh);
    connect(m_searchEdit,&QLineEdit::textChanged,this,[this](const QString &s){m_proxy->setSearchText(s);});
    connect(m_statusFilter,&QComboBox::currentIndexChanged,this,[this]{m_proxy->setStatusFilter(m_statusFilter->currentData().toString());});
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &current, const QModelIndex &) {
        if (!current.isValid()) {
            emit deviceSelectionChanged({});
            return;
        }
        const QModelIndex source = m_proxy->mapToSource(current);
        emit deviceSelectionChanged(m_model->item(source.row(), 1)->text());
    });
    refresh();
}

QComboBox *DevicesPage::statusFilter() const{return m_statusFilter;}
QLineEdit *DevicesPage::searchEdit() const{return m_searchEdit;}
QLabel *DevicesPage::countLabel() const{return m_countLabel;}
QTableView *DevicesPage::tableView() const{return m_table;}
QStandardItemModel *DevicesPage::sourceModel() const{return m_model;}
DeviceFilterProxyModel *DevicesPage::proxyModel() const{return m_proxy;}
DeviceDetailsWidget *DevicesPage::detailsWidget() const{return m_details;}

void DevicesPage::clearDevices(){m_model->removeRows(0,m_model->rowCount());m_details->clear();}
void DevicesPage::removeDevice(const QString &ip)
{
    const auto found = m_model->findItems(ip, Qt::MatchExactly, 1);
    if (found.isEmpty())
        return;

    const int row = found.constFirst()->row();
    const QModelIndex current = m_table->currentIndex();
    const bool selected = current.isValid()
        && m_proxy->mapToSource(current).row() == row;
    m_model->removeRow(row);

    if (m_details->ipAddress() == ip)
        m_details->clear();
    if (selected) {
        m_table->selectionModel()->clearCurrentIndex();
        emit deviceSelectionChanged({});
    }
}
void DevicesPage::upsertDevice(const Device &d)
{
    const QString ip=d.address.toString(); if(ip.isEmpty())return;
    const QString status=d.notObservedInLatestScan?QCoreApplication::translate("LeoRadar","Son turda görülmedi"):
        d.reachability==DeviceReachability::Reachable?QCoreApplication::translate("LeoRadar", "Çevrimiçi"):QCoreApplication::translate("LeoRadar", "Bilinmiyor");
    const auto applyStatus=[&](QStandardItem *item) {
        item->setData(d.reachability == DeviceReachability::Reachable,DeviceOnlineRole);
        item->setData(d.notObservedInLatestScan,DeviceMissedRole);
        item->setData(d.lastObservedUtc,DeviceObservedRole);
        item->setToolTip(d.lastObservedUtc.isValid()?QCoreApplication::translate("LeoRadar","Son gözlem: %1")
            .arg(QLocale().toString(d.lastObservedUtc.toLocalTime(),QLocale::ShortFormat)):QString());
    };
    const QString host=d.hostname.isEmpty()?"—":d.hostname;
    const QString mac=d.macAddress.isEmpty()?"—":d.macAddress;
    const QString vendor=d.vendor.isEmpty()?"—":d.vendor;
    const QString latency=d.latencyMs?QString("%1 ms").arg(*d.latencyMs,0,'f',1):"—";
    const QVariant latencyValue = d.latencyMs ? QVariant(*d.latencyMs) : QVariant();
    const auto found=m_model->findItems(ip,Qt::MatchExactly,1);
    if(!found.isEmpty()){
        const int row=found.constFirst()->row();
        m_model->item(row,0)->setText(status);m_model->item(row,2)->setText(host);
        m_model->item(row,3)->setText(mac);m_model->item(row,4)->setText(vendor);
        m_model->item(row,5)->setText(latency);
        m_model->item(row,5)->setData(latencyValue, DeviceLatencyRole);
        applyStatus(m_model->item(row,0));
        const QModelIndex current = m_table->currentIndex();
        if (current.isValid() && m_proxy->mapToSource(current).row() == row)
            m_details->setDevice(&d);
        return;
    }
    auto *statusItem=new QStandardItem(status);
    applyStatus(statusItem);
    auto *ipItem=new QStandardItem(ip);ipItem->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *latencyItem = new QStandardItem(latency);
    latencyItem->setData(latencyValue, DeviceLatencyRole);
    m_model->appendRow({statusItem,ipItem,new QStandardItem(host),new QStandardItem(mac),new QStandardItem(vendor),latencyItem,new QStandardItem("—"),new QStandardItem("—")});
    if(!m_table->currentIndex().isValid()&&m_proxy->rowCount()>0){const auto first=m_proxy->index(0,0);m_table->setCurrentIndex(first);m_table->selectRow(first.row());}
}
void DevicesPage::updateCount()
{
    const int total=m_model->rowCount(), visible=m_proxy->rowCount();
    m_countLabel->setText(total==visible?QString(QCoreApplication::translate("LeoRadar", "%1 cihaz")).arg(total):QString(QCoreApplication::translate("LeoRadar", "%1 / %2 cihaz")).arg(visible).arg(total));
    if(!m_table->currentIndex().isValid()&&visible>0){const auto first=m_proxy->index(0,0);m_table->setCurrentIndex(first);m_table->selectRow(first.row());}
}

void DevicesPage::setSelectedDevice(const Device *device) { m_details->setDevice(device); }

void DevicesPage::retranslateDynamic()
{
    for (int row = 0; row < m_model->rowCount(); ++row) {
        auto *item = m_model->item(row, 0);
        item->setText(item->data(DeviceMissedRole).toBool()?QCoreApplication::translate("LeoRadar","Son turda görülmedi"):
            item->data(DeviceOnlineRole).toBool()?QCoreApplication::translate("LeoRadar", "Çevrimiçi")
            : QCoreApplication::translate("LeoRadar", "Bilinmiyor"));
        const auto seen=item->data(DeviceObservedRole).toDateTime();
        item->setToolTip(seen.isValid()?QCoreApplication::translate("LeoRadar","Son gözlem: %1")
            .arg(QLocale().toString(seen.toLocalTime(),QLocale::ShortFormat)):QString());
    }
    updateCount();
}

bool DevicesPage::selectAddress(const QString &ip)
{
    const auto found = m_model->findItems(ip, Qt::MatchExactly, 1);
    if (found.isEmpty()) return false;
    const auto source = m_model->index(found.first()->row(), 0);
    auto index = m_proxy->mapFromSource(source);
    if (!index.isValid()) {
        // Explicit navigation from the map must reveal the requested device.
        m_searchEdit->clear();
        m_statusFilter->setCurrentIndex(0);
        index = m_proxy->mapFromSource(source);
    }
    if (!index.isValid()) return false;
    m_table->setCurrentIndex(index);
    m_table->selectRow(index.row());
    m_table->scrollTo(index);
    return true;
}
