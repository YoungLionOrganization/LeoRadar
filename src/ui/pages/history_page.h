#pragma once
#include "scan_history.h"
#include <QWidget>
class QLineEdit;
class QComboBox;
class QTableWidget;
class QLabel;
class QPushButton;

class HistoryPage final : public QWidget {
    Q_OBJECT
public:
    explicit HistoryPage(QWidget *parent = nullptr);
    void setEntries(const QVector<HistoryEntry> &entries);
    void setStorageError(const QString &error);
    void retranslate();
signals:
    void removeRequested(const QString &id);
    void clearRequested();
private:
    const HistoryEntry *selected() const;
    void refresh();
    void details();
    void comparePrevious();
    void exportEntry();
    QVector<HistoryEntry> m_entries;
    QLineEdit *m_search{};
    QComboBox *m_filter{};
    QTableWidget *m_table{};
    QTableWidget *m_devices{};
    QLabel *m_summary{};
    QLabel *m_error{};
    QPushButton *m_remove{};
    QPushButton *m_clear{};
    QPushButton *m_compare{};
    QPushButton *m_export{};
};
