#pragma once

#include "scanner.h"

class IcmpProbe final
{
public:
    // Runs one platform-specific ping process for an IPv4 target.
    // The executable path is explicit so process behavior can be tested without
    // depending on the host PATH or contacting a real network.
    static NetworkScanner::ProbeResult run(
        const QString &executable,
        const QString &ip,
        int timeoutMs,
        const NetworkScanner::CancelCheck &shouldStop,
        const QString &interfaceName = {},
        const QHostAddress &sourceAddress = {});
};
