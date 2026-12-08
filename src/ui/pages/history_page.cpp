#include "history_page.h"
#include <QCoreApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QSplitter>
#include <QAbstractItemView>

namespace {
QString t(const char *s) { return QCoreApplication::translate("LeoRadar",s); }
int state(const HistoryEntry &e) { return !e.report.error.isEmpty()?3:e.report.cancelled?2:1; }
QString stateText(int s) { return s==3?t("Başarısız"):s==2?t("İptal edildi"):t("Tamamlandı"); }
QTableWidgetItem *cell(const QString &s) { return new QTableWidgetItem(s); }
void configure(QTableWidget *table) {
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
}
}
HistoryPage::HistoryPage(QWidget *parent):QWidget(parent)
{
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(4,8,4,8); layout->setSpacing(10);
    auto *title=new QLabel(t("Geçmiş"),this); title->setObjectName("PageTitle"); layout->addWidget(title);
    auto *hint=new QLabel(t("Son 50 tarama bu cihazda saklanır. Sonuçlar tarama bitişindeki anlık görüntüdür."),this);
    hint->setObjectName("Subtitle"); hint->setWordWrap(true); layout->addWidget(hint);
    auto *filters=new QHBoxLayout;
    m_search=new QLineEdit(this); m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(t("Tarama hedefi, adaptör veya cihaz ara…"));
    filters->addWidget(m_search,1);
    m_filter=new QComboBox(this);
    for(int i=0;i<4;++i) m_filter->addItem(i==0?t("Tüm durumlar"):stateText(i),i);
    filters->addWidget(m_filter);
    m_clear=new QPushButton(t("Geçmişi temizle"),this); filters->addWidget(m_clear);
    layout->addLayout(filters);
    m_error=new QLabel(this); m_error->setWordWrap(true); m_error->setTextFormat(Qt::PlainText); m_error->hide(); layout->addWidget(m_error);
    auto *splitter=new QSplitter(Qt::Vertical,this);
    m_table=new QTableWidget(0,5,splitter); m_table->setObjectName("HistoryTable"); configure(m_table);
    auto *lower=new QWidget(splitter); auto *lowerLayout=new QVBoxLayout(lower);
    lowerLayout->setContentsMargins(0,0,0,0);
    m_summary=new QLabel(lower); m_summary->setTextFormat(Qt::PlainText);
    m_summary->setWordWrap(true); m_summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lowerLayout->addWidget(m_summary);
    auto *actions=new QHBoxLayout;
    m_compare=new QPushButton(t("Önceki taramayla karşılaştır"),lower);
    m_export=new QPushButton(t("JSON dışa aktar"),lower);
    m_remove=new QPushButton(t("Kaydı sil"),lower);
    actions->addWidget(m_compare); actions->addWidget(m_export); actions->addWidget(m_remove);
    lowerLayout->addLayout(actions);
    m_devices=new QTableWidget(0,6,lower); configure(m_devices); lowerLayout->addWidget(m_devices,1);
    splitter->addWidget(m_table); splitter->addWidget(lower); splitter->setStretchFactor(0,1); splitter->setStretchFactor(1,2);
    layout->addWidget(splitter,1);
    connect(m_search,&QLineEdit::textChanged,this,[this]{refresh();});
    connect(m_filter,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(m_table,&QTableWidget::itemSelectionChanged,this,&HistoryPage::details);
    connect(m_compare,&QPushButton::clicked,this,&HistoryPage::comparePrevious);
    connect(m_export,&QPushButton::clicked,this,&HistoryPage::exportEntry);
    connect(m_remove,&QPushButton::clicked,this,[this]{
        const auto *e=selected(); if(!e)return; const auto id=e->id;
        if(QMessageBox::question(this,t("Kaydı sil"),t("Seçilen tarama kaydı silinsin mi?"))==QMessageBox::Yes)
            emit removeRequested(id);
    });
    connect(m_clear,&QPushButton::clicked,this,[this]{
        if(QMessageBox::question(this,t("Geçmişi temizle"),t("Tüm tarama geçmişi kalıcı olarak silinsin mi?"))==QMessageBox::Yes)
            emit clearRequested();
    });
    retranslate();
}
void HistoryPage::setEntries(const QVector<HistoryEntry> &entries) { m_entries=entries; refresh(); }
void HistoryPage::setStorageError(const QString &error) {m_error->setText(error);m_error->setVisible(!error.isEmpty());}
void HistoryPage::retranslate() {
    m_table->setHorizontalHeaderLabels({t("Tarih"),t("TARAMA HEDEFİ"),t("DURUM"),t("Cihazlar"),t("Süre")});
    m_devices->setHorizontalHeaderLabels({t("IP ADRESİ"),t("ANA MAKİNE ADI"),t("MAC ADRESİ"),t("ÜRETİCİ"),t("DURUM"),t("GECİKME")});
    for(int i=0;i<4;++i)m_filter->setItemText(i,i==0?t("Tüm durumlar"):stateText(i));
    refresh();
}
const HistoryEntry *HistoryPage::selected() const {
    const int row=m_table->currentRow();
    if(row<0||!m_table->item(row,0))return nullptr;
    const QString id=m_table->item(row,0)->data(Qt::UserRole).toString();
    for(const auto &e:m_entries)if(e.id==id)return &e;
    return nullptr;
}
void HistoryPage::refresh() {
    const auto *old=selected(); const QString selectedId=old?old->id:QString();
    QSignalBlocker block(m_table); m_table->setRowCount(0);
    const QString query=m_search->text().trimmed();
    int selectedRow=-1;
    for(const auto &e:m_entries) {
        if(m_filter->currentData().toInt()!=0&&m_filter->currentData().toInt()!=state(e))continue;
        bool match=query.isEmpty()||e.target.contains(query,Qt::CaseInsensitive)||e.adapter.contains(query,Qt::CaseInsensitive);
        if(!match)for(const auto &d:e.devices)
            if(d.address.toString().contains(query,Qt::CaseInsensitive)||d.hostname.contains(query,Qt::CaseInsensitive)||d.macAddress.contains(query,Qt::CaseInsensitive)){match=true;break;}
        if(!match)continue;
        const int row=m_table->rowCount();m_table->insertRow(row);
        auto *date=cell(e.startedUtc.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"));date->setData(Qt::UserRole,e.id);
        m_table->setItem(row,0,date);m_table->setItem(row,1,cell(e.target));m_table->setItem(row,2,cell(stateText(state(e))));
        m_table->setItem(row,3,cell(QString::number(e.devices.size())));
        m_table->setItem(row,4,cell(QString::number(e.durationMs/1000.0,'f',2)+" s"));
        if(e.id==selectedId)selectedRow=row;
    }
    if(m_table->rowCount())m_table->selectRow(selectedRow<0?0:selectedRow);
    m_clear->setEnabled(!m_entries.isEmpty());details();
}
void HistoryPage::details() {
    const auto *e=selected(); m_devices->setRowCount(0);
    m_remove->setEnabled(e);m_export->setEnabled(e);m_compare->setEnabled(false);
    if(!e){m_summary->setText(t("Henüz tarama kaydı yok."));return;}
    const QString scanSummary = QStringLiteral("%1 · %2 · %3/%4\n%5: %6 ms · %7: %8\n%9")
        .arg(e->target,stateText(state(*e))).arg(e->report.completedTargets).arg(e->report.totalTargets)
        .arg(t("Yanıt zaman aşımı")).arg(e->request.timeoutMs).arg(t("Eşzamanlı işçiler")).arg(e->request.concurrency)
        .arg(e->adapter + QStringLiteral("  ") + e->report.error + QStringLiteral("  ") + e->report.neighborError);
    QString dnsStatus;
    if (!e->request.resolveHostnames) {
        dnsStatus = t("DNS zenginleştirmesi kapalı");
    } else if (!e->pendingDnsLookupsAtSave.has_value()) {
        dnsStatus = t("Eski kayıtta DNS zenginleştirme durumu bilinmiyor");
    } else if (*e->pendingDnsLookupsAtSave > 0) {
        dnsStatus = t("DNS zenginleştirmesi eksik (%1 bekleyen sorgu)")
                        .arg(*e->pendingDnsLookupsAtSave);
    } else {
        dnsStatus = t("Kayıt anında bekleyen DNS sorgusu yok");
    }
    QStringList providerLines;
    for (auto it=e->report.providerStatuses.cbegin();
         it!=e->report.providerStatuses.cend();++it) {
        if (it->state==DiscoveryProviderState::NotRequested)
            continue;
        QString line=discoveryProviderName(it.key())+QStringLiteral(": ")
            +discoveryProviderStateName(it->state)
            +QStringLiteral(" · ")+t("Gözlem: %1").arg(it->observationCount);
        if (it->lastObservationUtc.isValid())
            line+=QStringLiteral(" · ")+t("Son gözlem: %1")
                .arg(it->lastObservationUtc.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"));
        if (!it->error.isEmpty())
            line+=QStringLiteral(" · ")+it->error;
        providerLines.append(line);
    }
    QString summary=scanSummary+QStringLiteral("\n")+dnsStatus;
    if (!providerLines.isEmpty())
        summary+=QStringLiteral("\n")+t("Keşif sağlayıcıları")+QStringLiteral(":\n")
            +providerLines.join(QStringLiteral("\n"));
    m_summary->setText(summary);
    for(const auto &d:e->devices){
        const int row=m_devices->rowCount();m_devices->insertRow(row);
        const QStringList values{d.address.toString(),d.hostname,d.macAddress,d.vendor,
            d.reachability==DeviceReachability::Reachable?t("Çevrimiçi"):t("Bilinmiyor"),
            d.latencyMs?QString::number(*d.latencyMs,'f',1)+" ms":QStringLiteral("—")};
        for(int col=0;col<values.size();++col)m_devices->setItem(row,col,cell(values[col]));
    }
    bool found=false;
    for(const auto &other:m_entries){if(found&&other.target==e->target&&other.adapter==e->adapter){m_compare->setEnabled(true);break;}if(other.id==e->id)found=true;}
}
void HistoryPage::comparePrevious() {
    const auto *e=selected();if(!e)return;
    bool found=false;
    for(const auto &other:m_entries){
        if(found&&other.target==e->target&&other.adapter==e->adapter){
            const auto diff=ScanHistory::compare(other,*e);
            QMessageBox box(QMessageBox::Information,t("Önceki taramayla karşılaştır"),
                t("Yeni görülen: %1 · Görülmeyen: %2 · Değişen: %3").arg(diff.added.size()).arg(diff.missing.size()).arg(diff.changed.size()),QMessageBox::Ok,this);
            box.setTextFormat(Qt::PlainText);
            box.setDetailedText(t("Yeni görülen")+": "+diff.added.join(", ")+"\n"+t("Görülmeyen")+": "+diff.missing.join(", ")+"\n"+t("Değişen")+": "+diff.changed.join(", "));
            box.exec();return;
        }
        if(other.id==e->id)found=true;
    }
}
void HistoryPage::exportEntry() {
    const auto *e=selected();if(!e)return;
    const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"entry",e->toJson()}}).toJson(QJsonDocument::Indented);
    QString path=QFileDialog::getSaveFileName(this,t("JSON dışa aktar"),"leoradar-scan.json",t("JSON dosyası (*.json)"));
    if(path.isEmpty())return;
    if(!path.endsWith(".json",Qt::CaseInsensitive))path+=".json";
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())QMessageBox::warning(this,t("Dışa aktarma başarısız"),file.errorString());
}
