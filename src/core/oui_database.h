#pragma once
#include <QByteArray>
#include <QHash>
#include <QString>

class OuiDatabase final {
public:
    // IEEE text/CSV MA-L records; never use locally administered MACs.
    bool load(const QByteArray &data);
    bool loadLocal();
    QString lookup(const QString &mac) const;
    qsizetype size() const { return m_vendors.size(); }
private:
    QHash<quint32,QString> m_vendors;
};
