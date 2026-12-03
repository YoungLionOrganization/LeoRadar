#include "oui_database.h"
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <utility>

bool OuiDatabase::load(const QByteArray &data)
{
    if (data.isEmpty() || data.size()>32*1024*1024) return false;
    static const QRegularExpression text(QStringLiteral("^\\s*([0-9a-fA-F]{2})-([0-9a-fA-F]{2})-([0-9a-fA-F]{2})\\s+\\(hex\\)\\s+(.+)$"));
    static const QRegularExpression csv(QStringLiteral("^MA-L,([0-9a-fA-F]{6}),(?:\"((?:[^\"]|\"\")*)\"|([^,]*)),"));
    QHash<quint32,QString> next;
    for (const auto &line:QString::fromUtf8(data).split('\n')) {
        const auto match=text.match(line);
        QString prefix,vendor;
        if (match.hasMatch()) {
            prefix=match.captured(1)+match.captured(2)+match.captured(3);
            vendor=match.captured(4).trimmed();
        } else {
            const auto row=csv.match(line);
            if (!row.hasMatch()) continue;
            prefix=row.captured(1);
            vendor=(row.captured(2).isNull()?row.captured(3):row.captured(2)).replace(QStringLiteral("\"\""),QStringLiteral("\"")).trimmed();
        }
        bool ok=false; const auto key=prefix.toUInt(&ok,16);
        if (!ok || vendor.isEmpty() || vendor.size()>200 || (key&0x030000u)) continue;
        next.insert(key,vendor);
        if (next.size()>200000) return false;
    }
    if (next.isEmpty()) return false;
    m_vendors=std::move(next);
    return true;
}

bool OuiDatabase::loadLocal()
{
    const auto data=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QStringList paths={QDir(data).filePath(QStringLiteral("oui.csv")),QDir(data).filePath(QStringLiteral("oui.txt")),
        QStringLiteral("/usr/share/hwdata/oui.txt"),QStringLiteral("/usr/share/ieee-data/oui.txt"),QStringLiteral("/usr/share/misc/oui.txt")};
    for (const auto &path:paths) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly) && file.size()<=32*1024*1024 && load(file.readAll())) return true;
    }
    return false;
}

QString OuiDatabase::lookup(const QString &mac) const
{
    static const QRegularExpression valid(QStringLiteral("^[0-9a-fA-F]{2}([:-])[0-9a-fA-F]{2}\\1[0-9a-fA-F]{2}\\1[0-9a-fA-F]{2}\\1[0-9a-fA-F]{2}\\1[0-9a-fA-F]{2}$"));
    const QString normalized=mac.trimmed();
    if (!valid.match(normalized).hasMatch()) return {};
    const auto prefix=normalized.left(8).remove(':').remove('-').toUInt(nullptr,16);
    if ((prefix&0x030000u)||normalized==QStringLiteral("00:00:00:00:00:00")||normalized==QStringLiteral("00-00-00-00-00-00")) return {};
    return m_vendors.value(prefix);
}
