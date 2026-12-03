#include "desktop_status.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>
#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

DesktopStatus::DesktopStatus(const QString &directory)
{
    if (directory.isEmpty()) return;
    const QFileInfo info(directory);
    if (!info.isDir() || info.isSymLink()) return;
    m_path=QDir(directory).filePath(QStringLiteral("leoradar-widget-v1.json"));
}
DesktopStatus::~DesktopStatus() { clear(); }

QString DesktopStatus::runtimeDirectory()
{
#ifdef Q_OS_LINUX
    // Do not fall back to a globally shared temporary file.
    const auto directory=qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (directory.isEmpty() || !QDir::isAbsolutePath(directory)) return {};
    const QFileInfo info(directory);
    if (!info.isDir() || info.isSymLink() || info.ownerId()!=uint(getuid())) return {};
    if (info.permissions() & (QFileDevice::ReadGroup|QFileDevice::WriteGroup|QFileDevice::ExeGroup
        |QFileDevice::ReadOther|QFileDevice::WriteOther|QFileDevice::ExeOther)) return {};
    return directory;
#else
    return {};
#endif
}

bool DesktopStatus::publish(const QVector<Device> &devices,bool monitoring,bool scanning,
    quint64 rounds,const QDateTime &lastComplete,int nextSeconds,const QDateTime &now)
{
    if (m_path.isEmpty() || !now.isValid()) return false;
    if (!m_lock) {
        auto lock=std::make_unique<QLockFile>(m_path+QStringLiteral(".lock"));
        lock->setStaleLockTime(0);
        if (!lock->tryLock(0)) return false;
        m_lock=std::move(lock);
    }
    int online=0,missed=0;
    double sum=0;int samples=0;
    for (const auto &d:devices) {
        if (d.notObservedInLatestScan) {++missed;continue;}
        if (d.reachability!=DeviceReachability::Reachable) continue;
        ++online;
        if (d.latencyMs && std::isfinite(*d.latencyMs) && *d.latencyMs>=0) {
            sum+=*d.latencyMs;++samples;
        }
    }
    QJsonObject object{{"schema",1},{"updatedMs",double(now.toMSecsSinceEpoch())},
        {"monitoring",monitoring},{"scanning",scanning},{"devices",int(devices.size())},
        {"reachable",online},{"missed",missed},{"unknown",int(devices.size())-online-missed},
        {"rounds",double(rounds)},{"nextSeconds",qBound(-1,nextSeconds,300)},
        {"lastCompleteMs",lastComplete.isValid()?QJsonValue(double(lastComplete.toMSecsSinceEpoch())):QJsonValue(QJsonValue::Null)},
        {"averageLatencyMs",samples?QJsonValue(sum/samples):QJsonValue(QJsonValue::Null)}};
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)) return false;
    const auto bytes=QJsonDocument(object).toJson(QJsonDocument::Compact);
    return file.write(bytes)==bytes.size() && file.commit();
}

void DesktopStatus::clear()
{
    if (!m_lock) return;
    QFile::remove(m_path);
    m_lock.reset();
}
