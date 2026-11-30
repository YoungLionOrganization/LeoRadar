#if defined(_WIN32)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif

#include "neighbor_table.h"

#include <QAbstractSocket>
#include <QByteArray>
#include <QHostAddress>

#include <cstddef>
#include <cstring>

#ifdef Q_OS_LINUX
#include <arpa/inet.h>
#include <errno.h>
#include <linux/netlink.h>
#include <linux/neighbour.h>
#include <linux/rtnetlink.h>
#include <net/if_arp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#elif defined(Q_OS_WIN)
#elif defined(Q_OS_WIN)
    ULONG tableSize = 0;
    ULONG result = GetIpNetTable(nullptr, &tableSize, FALSE);
    if (result == ERROR_NO_DATA)
        return report;
    if (result != ERROR_INSUFFICIENT_BUFFER && result != NO_ERROR) {
        report.error = QStringLiteral("Windows ARP tablosu boyutu alınamadı (hata %1).")
                           .arg(result);
        return report;
    }
    if (tableSize == 0)
        return report;

    QByteArray tableBuffer;
    tableBuffer.resize(static_cast<qsizetype>(tableSize));
    auto *table = reinterpret_cast<PMIB_IPNETTABLE>(tableBuffer.data());
    result = GetIpNetTable(table, &tableSize, FALSE);
    if (result == ERROR_NO_DATA)
        return report;
    if (result != NO_ERROR) {
        report.error = QStringLiteral("Windows ARP tablosu okunamadı (hata %1).")
                           .arg(result);
        return report;
    }

    for (DWORD index = 0; index < table->dwNumEntries; ++index) {
        const MIB_IPNETROW &row = table->table[index];
        if ((request.interfaceIndex > 0
             && row.dwIndex != static_cast<DWORD>(request.interfaceIndex))
            || row.dwPhysAddrLen != 6)
            continue;

        const quint32 address = ntohl(row.dwAddr);
        if (address == 0 || !belongsToRequest(address, request))
            continue;

        const QString mac = macAddress(row.bPhysAddr, row.dwPhysAddrLen);
        if (!mac.isEmpty())
            report.observations.append(observationFor(address, mac, false));
    }

#elif defined(Q_OS_MACOS)
    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_LLINFO};
    size_t bufferLength = 0;
    if (::sysctl(mib, 6, nullptr, &bufferLength, nullptr, 0) < 0) {
        report.error = QStringLiteral("macOS ARP tablosu boyutu alınamadı: %1")
                           .arg(QString::fromLocal8Bit(std::strerror(errno)));
        return report;
    }
    if (bufferLength == 0)
        return report;

    QByteArray buffer;
    bool readSucceeded = false;
    for (int attempt = 0; attempt < 3; ++attempt) {
        buffer.resize(static_cast<qsizetype>(bufferLength));
        size_t actualLength = static_cast<size_t>(buffer.size());
        if (::sysctl(mib, 6, buffer.data(), &actualLength, nullptr, 0) == 0) {
            buffer.resize(static_cast<qsizetype>(actualLength));
            readSucceeded = true;
            break;
        }
        if (errno != ENOMEM || attempt == 2) {
            report.error = QStringLiteral("macOS ARP tablosu okunamadı: %1")
                               .arg(QString::fromLocal8Bit(std::strerror(errno)));
            return report;
        }
        if (::sysctl(mib, 6, nullptr, &bufferLength, nullptr, 0) < 0) {
            report.error = QStringLiteral("macOS ARP tablosu yeniden boyutlandırılamadı.");
            return report;
        }
    }
    if (!readSucceeded) {
        report.error = QStringLiteral("macOS ARP tablosu tutarlı biçimde okunamadı.");
        return report;
    }

    qsizetype offset = 0;
    while (offset + static_cast<qsizetype>(sizeof(rt_msghdr)) <= buffer.size()) {
        const auto *message = reinterpret_cast<const rt_msghdr *>(buffer.constData() + offset);
        if (message->rtm_msglen < sizeof(rt_msghdr)
            || offset + message->rtm_msglen > buffer.size())
            break;
        if (message->rtm_version != RTM_VERSION
            || (message->rtm_flags & RTF_LLINFO) == 0
            || (message->rtm_flags & RTF_REJECT) != 0) {
            offset += message->rtm_msglen;
            continue;
        }

        const char *cursor = reinterpret_cast<const char *>(message) + sizeof(rt_msghdr);
        const char *end = reinterpret_cast<const char *>(message) + message->rtm_msglen;
        const sockaddr_inarp *destination = nullptr;
        const sockaddr_dl *linkLayer = nullptr;
        for (int addressIndex = 0; addressIndex < RTAX_MAX; ++addressIndex) {
            if ((message->rtm_addrs & (1 << addressIndex)) == 0)
                continue;
            if (cursor + sizeof(sockaddr) > end)
                break;

            const auto *socketAddress = reinterpret_cast<const sockaddr *>(cursor);
            if (socketAddress->sa_len != 0
                && socketAddress->sa_len < offsetof(sockaddr, sa_data))
                break;
            const size_t addressLength = socketAddress->sa_len == 0
                ? sizeof(long)
                : 1 + ((socketAddress->sa_len - 1) | (sizeof(long) - 1));
            if (addressLength == 0 || cursor + addressLength > end)
                break;

            if (addressIndex == RTAX_DST
                && socketAddress->sa_family == AF_INET
                && socketAddress->sa_len >= sizeof(sockaddr_inarp))
                destination = reinterpret_cast<const sockaddr_inarp *>(socketAddress);
            if (addressIndex == RTAX_GATEWAY
                && socketAddress->sa_family == AF_LINK
                && socketAddress->sa_len >= offsetof(sockaddr_dl, sdl_data)) {
                const auto *candidate = reinterpret_cast<const sockaddr_dl *>(socketAddress);
                const size_t available = socketAddress->sa_len - offsetof(sockaddr_dl, sdl_data);
                if (candidate->sdl_nlen <= available
                    && candidate->sdl_alen <= available - candidate->sdl_nlen)
                    linkLayer = candidate;
            }
            cursor += addressLength;
        }

        if (destination && linkLayer && linkLayer->sdl_alen == 6
            && (request.interfaceIndex <= 0
                || linkLayer->sdl_index == request.interfaceIndex)) {
            const quint32 address = ntohl(destination->sin_addr.s_addr);
            const auto *linkBytes = reinterpret_cast<const unsigned char *>(
                reinterpret_cast<const char *>(linkLayer)
                + offsetof(sockaddr_dl, sdl_data) + linkLayer->sdl_nlen);
            const QString mac = macAddress(linkBytes, linkLayer->sdl_alen);
            if (address != 0 && belongsToRequest(address, request) && !mac.isEmpty())
                report.observations.append(observationFor(address, mac, false));
        }
        offset += message->rtm_msglen;
    }
#else
    Q_UNUSED(request);
    report.error = QStringLiteral("Bu platformda IPv4 komşu tablosu desteği bulunmuyor.");
#endif

    return report;
}
