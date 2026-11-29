#pragma once

#include "device.h"
#include "scanner.h"

struct NeighborTableReport
{
    QVector<DeviceObservation> observations;
    QString error;
};

// Reads the operating system's existing IPv4 neighbor cache. It does not send
// raw ARP packets or require elevated privileges.
class NeighborTableReader final
{
public:
    static NeighborTableReport read(const ScanRequest &request);
};
