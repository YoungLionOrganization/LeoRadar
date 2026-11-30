#pragma once

#include "scanner.h"

#include <optional>

struct ArpProbeResult
{
    enum class Outcome
    {
        Found,
        NoResponse,
        Cancelled,
        Failed
    };

    Outcome outcome{Outcome::NoResponse};
    std::optional<DeviceObservation> observation{};
    QString error;
};

// Sends one bounded ARP request to one IPv4 host on the selected local interface.
// Linux currently uses an AF_PACKET raw socket and therefore requires CAP_NET_RAW
// (or equivalent privileges). Unsupported platforms fail explicitly.
class ActiveArpProbe final
{
public:
    static ArpProbeResult run(const ScanRequest &request,
                              const QString &targetIp,
                              int timeoutMs,
                              const NetworkScanner::CancelCheck &shouldCancel = {});
};
