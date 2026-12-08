#pragma once
#include "scanner.h"
#include <QByteArray>

struct LocalServiceReport {
    QVector<DeviceObservation> observations;
    QString error;
    bool cancelled{false};
    QMap<DiscoveryProvider, DiscoveryProviderStatus> providerStatuses;
};

class LocalServiceDiscovery final {
public:
    static LocalServiceReport scan(const ScanRequest &request,const NetworkScanner::CancelCheck &cancel);
    static std::optional<DeviceObservation> parseSsdp(const QByteArray &packet,const QHostAddress &sender);
    static std::optional<DeviceObservation> parseMdns(const QByteArray &packet,const QHostAddress &sender,quint16 queryId);
};
