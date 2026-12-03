#pragma once
#include "device.h"
#include <QJsonObject>
#include <QLockFile>
#include <memory>

// Read-only aggregate status for same-user desktop clients; no network identifiers.
class DesktopStatus final {
public:
    explicit DesktopStatus(const QString &runtimeDirectory);
    ~DesktopStatus();
    bool publish(const QVector<Device> &devices, bool monitoring, bool scanning,
        quint64 rounds, const QDateTime &lastComplete, int nextSeconds,
        const QDateTime &now = QDateTime::currentDateTimeUtc());
    void clear();
    bool ownsFile() const { return bool(m_lock); }
    static QString runtimeDirectory();
private:
    QString m_path;
    std::unique_ptr<QLockFile> m_lock;
};
