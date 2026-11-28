#pragma once

#include <QString>
#include <QVector>
#include <QHostAddress>
#include <functional>

struct ScanResult
{
    QString ip;
    QString hostname;
    QString status;
};

struct ScanRequest
{
    QHostAddress network;
    int prefixLength{24};
    int timeoutMs{1000};
};

class NetworkScanner
{
public:
    using CancelCheck = std::function<bool()>;
    using ResultCallback = std::function<void(const ScanResult &)>;

    static bool parseCidr(const QString &cidr, ScanRequest &request, QString &error);
    static QVector<ScanResult> scan(const ScanRequest &request,
                                    const CancelCheck &shouldCancel,
                                    const ResultCallback &onResult = {});
};
