#pragma once
#include "scanner.h"
#include <QDateTime>
#include <QJsonObject>
#include <QSet>
#include <optional>

struct HistoryEntry {
    QString id;
    QDateTime startedUtc;
    qint64 durationMs{0};
    QString target;
    QString adapter;
    ScanRequest request;
    ScanReport report;
    QVector<Device> devices;
    // Number of reverse-DNS lookups still pending when this snapshot was saved.
    // Missing means a legacy record whose enrichment state was not recorded.
    std::optional<int> pendingDnsLookupsAtSave;
    QJsonObject toJson() const;
    static std::optional<HistoryEntry> fromJson(const QJsonObject &object);
};

struct HistoryDiff {
    QStringList added, missing, changed;
};

class ScanHistory {
public:
    static constexpr int MaximumEntries = 50;
    explicit ScanHistory(QString path);
    bool load(QString &error);
    bool append(const HistoryEntry &entry, QString &error);
    bool remove(const QString &id, QString &error);
    bool clear(QString &error);
    const QVector<HistoryEntry> &entries() const { return m_entries; }
    static HistoryDiff compare(const HistoryEntry &older, const HistoryEntry &newer);
private:
    bool persist(const QVector<HistoryEntry> &entries, QString &error);
    QString m_path;
    QVector<HistoryEntry> m_entries;
    bool m_writable{true};
};
