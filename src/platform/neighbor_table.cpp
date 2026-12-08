#include "neighbor_table.h"
#include "network_interface_discovery.h"
#include <QCoreApplication>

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
#include <sdkddkver.h>
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0600
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#if !defined(WINVER) || WINVER < 0x0600
#undef WINVER
#define WINVER 0x0600
#endif
#if !defined(NTDDI_VERSION) || NTDDI_VERSION < NTDDI_VISTA
#undef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_VISTA
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#elif defined(Q_OS_MACOS)
#include <arpa/inet.h>
#include <errno.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <netinet/if_ether.h>
#include <netinet/in.h>
#include <sys/sysctl.h>
#endif

namespace {
quint32 networkMask(int prefixLength)
{
    if (prefixLength <= 0 || prefixLength > 32)
        return 0;
    return 0xFFFFFFFFu << (32 - prefixLength);
}

bool belongsToRequest(quint32 address, const ScanRequest &request)
{
    const quint32 mask = networkMask(request.prefixLength);
    return (address & mask) == (request.network.toIPv4Address() & mask);
}

bool matchesNeighborInterface(
    quint32 address, int neighborInterfaceIndex, const ScanRequest &request,
    bool &routeLookupFailed)
{
    if (request.interfaceIndex > 0)
        return neighborInterfaceIndex == request.interfaceIndex;

    const auto routeIndex = NetworkInterfaceDiscovery::routeInterfaceIndex(
        QHostAddress(address));
    if (!routeIndex.has_value()) {
        routeLookupFailed = true;
        return false;
    }
    return *routeIndex == neighborInterfaceIndex;
}

QString macAddress(const unsigned char *bytes, size_t length)
{
    if (!bytes || length != 6)
        return {};

    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg(static_cast<uint>(bytes[0]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[1]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[2]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[3]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[4]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[5]), 2, 16, QLatin1Char('0'))
        .toLower();
}

DeviceObservation observationFor(quint32 address, const QString &mac,
                                     NeighborCacheState state,
                                     const QDateTime &cacheReadUtc)
{
    DeviceObservation observation;
    observation.address = QHostAddress(address);
    observation.method = DiscoveryMethod::Arp;
    observation.provider = DiscoveryProvider::NeighborCache;
    observation.macAddress = mac;
    observation.reachable = state == NeighborCacheState::Reachable;
    observation.observedUtc = cacheReadUtc;
    observation.neighborCacheReadUtc = cacheReadUtc;
    observation.neighborState = state;
    return observation;
}

#ifdef Q_OS_LINUX
NeighborCacheState neighborStateFromLinux(unsigned short state)
{
    if ((state & NUD_REACHABLE) != 0)
        return NeighborCacheState::Reachable;
    if ((state & NUD_INCOMPLETE) != 0)
        return NeighborCacheState::Incomplete;
    if ((state & NUD_FAILED) != 0)
        return NeighborCacheState::Failed;
    if ((state & NUD_PROBE) != 0)
        return NeighborCacheState::Probe;
    if ((state & NUD_DELAY) != 0)
        return NeighborCacheState::Delay;
    if ((state & NUD_STALE) != 0)
        return NeighborCacheState::Stale;
    if ((state & NUD_PERMANENT) != 0)
        return NeighborCacheState::Permanent;
    if ((state & NUD_NOARP) != 0)
        return NeighborCacheState::NoArp;
    return NeighborCacheState::Unknown;
}
#elif defined(Q_OS_WIN)
struct LeoNeighborIpNetRow2
{
    SOCKADDR_INET Address;
    ULONG InterfaceIndex;
    ULONGLONG InterfaceLuid;
    UCHAR PhysicalAddress[32];
    ULONG PhysicalAddressLength;
    NL_NEIGHBOR_STATE State;
    union {
        struct {
            BOOLEAN IsRouter : 1;
            BOOLEAN IsUnreachable : 1;
        } FlagBits;
        UCHAR Flags;
    };
    union {
        ULONG LastReachable;
        ULONG LastUnreachable;
    } ReachabilityTime;
};

struct LeoNeighborIpNetTable2
{
    ULONG NumEntries;
    LeoNeighborIpNetRow2 Table[1];
};

using GetIpNetTable2Function = DWORD (WINAPI *)(ADDRESS_FAMILY,
                                                LeoNeighborIpNetTable2 **);
using FreeMibTableFunction = VOID (WINAPI *)(PVOID);

NeighborCacheState neighborStateFromWindows(NL_NEIGHBOR_STATE state)
{
    switch (state) {
    case NlnsReachable: return NeighborCacheState::Reachable;
    case NlnsStale: return NeighborCacheState::Stale;
    case NlnsDelay: return NeighborCacheState::Delay;
    case NlnsProbe: return NeighborCacheState::Probe;
    case NlnsUnreachable: return NeighborCacheState::Unreachable;
    case NlnsIncomplete: return NeighborCacheState::Incomplete;
    case NlnsPermanent: return NeighborCacheState::Permanent;
    default: return NeighborCacheState::Unknown;
    }
}
#endif
}

NeighborTableReport NeighborTableReader::read(const ScanRequest &request)
{
    NeighborTableReport report;
    bool routeLookupFailed = false;
    if (request.network.protocol() != QAbstractSocket::IPv4Protocol
        || request.network.isNull()
        || request.prefixLength < 20 || request.prefixLength > 30
        || request.interfaceIndex < 0) {
        report.error = QCoreApplication::translate("LeoRadar", "Komşu tablosu için geçerli bir IPv4 tarama isteği gerekir.");
        return report;
    }

    const QDateTime cacheReadUtc = QDateTime::currentDateTimeUtc();

#ifdef Q_OS_LINUX
    const int socketFd = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    if (socketFd < 0) {
        report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu açılamadı: %1")
                           .arg(QString::fromLocal8Bit(std::strerror(errno)));
        return report;
    }

    timeval receiveTimeout{};
    receiveTimeout.tv_sec = 2;
    if (::setsockopt(socketFd, SOL_SOCKET, SO_RCVTIMEO,
                     &receiveTimeout, sizeof(receiveTimeout)) < 0) {
        report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu zaman aşımı ayarlanamadı: %1")
                           .arg(QString::fromLocal8Bit(std::strerror(errno)));
        ::close(socketFd);
        return report;
    }

    sockaddr_nl localAddress{};
    localAddress.nl_family = AF_NETLINK;
    if (::bind(socketFd, reinterpret_cast<sockaddr *>(&localAddress),
               sizeof(localAddress)) < 0) {
        report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu soketi bağlanamadı: %1")
                           .arg(QString::fromLocal8Bit(std::strerror(errno)));
        ::close(socketFd);
        return report;
    }

    struct {
        nlmsghdr header;
        ndmsg message;
    } requestMessage{};
    requestMessage.header.nlmsg_len = NLMSG_LENGTH(sizeof(ndmsg));
    requestMessage.header.nlmsg_type = RTM_GETNEIGH;
    requestMessage.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
    requestMessage.header.nlmsg_seq = 1;
    requestMessage.message.ndm_family = AF_INET;
    requestMessage.message.ndm_ifindex = request.interfaceIndex;

    sockaddr_nl kernelAddress{};
    kernelAddress.nl_family = AF_NETLINK;
    const ssize_t sent = ::sendto(socketFd, &requestMessage,
                                  requestMessage.header.nlmsg_len, 0,
                                  reinterpret_cast<sockaddr *>(&kernelAddress),
                                  sizeof(kernelAddress));
    if (sent != static_cast<ssize_t>(requestMessage.header.nlmsg_len)) {
        report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu isteği gönderilemedi: %1")
                           .arg(QString::fromLocal8Bit(std::strerror(errno)));
        ::close(socketFd);
        return report;
    }

    bool finished = false;
    while (!finished) {
        alignas(nlmsghdr) char buffer[32768];
        const ssize_t received = ::recv(socketFd, buffer, sizeof(buffer), 0);
        if (received < 0) {
            report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu okunamadı: %1")
                               .arg(QString::fromLocal8Bit(std::strerror(errno)));
            break;
        }
        if (received == 0) {
            report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu beklenmedik biçimde sonlandı.");
            break;
        }

        int remaining = static_cast<int>(received);
        for (nlmsghdr *header = reinterpret_cast<nlmsghdr *>(buffer);
             NLMSG_OK(header, remaining);
             header = NLMSG_NEXT(header, remaining)) {
            if (header->nlmsg_seq != requestMessage.header.nlmsg_seq)
                continue;

            if (header->nlmsg_type == NLMSG_DONE) {
                if (header->nlmsg_flags & NLM_F_DUMP_INTR)
                    report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu dökümü kesintiye uğradı.");
                finished = true;
                break;
            }
            if (header->nlmsg_type == NLMSG_ERROR) {
                if (header->nlmsg_len >= NLMSG_LENGTH(sizeof(nlmsgerr))) {
                    const auto *netlinkError =
                        reinterpret_cast<const nlmsgerr *>(NLMSG_DATA(header));
                    if (netlinkError->error != 0) {
                        report.error = QCoreApplication::translate("LeoRadar", "Linux komşu tablosu isteği başarısız: %1")
                                           .arg(QString::fromLocal8Bit(
                                               std::strerror(-netlinkError->error)));
                    }
                }
                finished = true;
                break;
            }
            if (header->nlmsg_type != RTM_NEWNEIGH
                || header->nlmsg_len < NLMSG_LENGTH(sizeof(ndmsg)))
                continue;

            const auto *neighbor = reinterpret_cast<const ndmsg *>(NLMSG_DATA(header));
            if (neighbor->ndm_family != AF_INET
                || (request.interfaceIndex > 0
                    && neighbor->ndm_ifindex != request.interfaceIndex)
                || (neighbor->ndm_flags & NTF_PROXY) != 0)
                continue;

            quint32 address = 0;
            QString mac;
            int attributeLength = static_cast<int>(header->nlmsg_len)
                - static_cast<int>(NLMSG_LENGTH(sizeof(ndmsg)));
            for (rtattr *attribute = RTM_RTA(neighbor);
                 RTA_OK(attribute, attributeLength);
                 attribute = RTA_NEXT(attribute, attributeLength)) {
                if (attribute->rta_type == NDA_DST
                    && RTA_PAYLOAD(attribute) >= sizeof(in_addr)) {
                    in_addr ipv4{};
                    std::memcpy(&ipv4, RTA_DATA(attribute), sizeof(ipv4));
                    address = ntohl(ipv4.s_addr);
                } else if (attribute->rta_type == NDA_LLADDR
                           && RTA_PAYLOAD(attribute) == 6) {
                    mac = macAddress(
                        static_cast<const unsigned char *>(RTA_DATA(attribute)), 6);
                }
            }

            if (mac.isEmpty() || address == 0 || !belongsToRequest(address, request)
                || !matchesNeighborInterface(address, neighbor->ndm_ifindex,
                                             request, routeLookupFailed))
                continue;

            // Only NUD_REACHABLE is positive liveness evidence. Other cache
            // states remain useful metadata but cannot refresh last-seen.
            report.observations.append(observationFor(
                address, mac, neighborStateFromLinux(neighbor->ndm_state), cacheReadUtc));
        }
    }
    ::close(socketFd);

#elif defined(Q_OS_WIN)
    HMODULE ipHelperModule = LoadLibraryW(L"iphlpapi.dll");
    if (!ipHelperModule) {
        report.error = QCoreApplication::translate(
            "LeoRadar", "Windows komşu tablosu kitaplığı yüklenemedi.");
        return report;
    }

    const auto getIpNetTable2 = reinterpret_cast<GetIpNetTable2Function>(
        GetProcAddress(ipHelperModule, "GetIpNetTable2"));
    const auto freeMibTable = reinterpret_cast<FreeMibTableFunction>(
        GetProcAddress(ipHelperModule, "FreeMibTable"));
    if (!getIpNetTable2 || !freeMibTable) {
        FreeLibrary(ipHelperModule);
        report.error = QCoreApplication::translate(
            "LeoRadar", "Windows komşu durumu API'si bu sistemde kullanılamıyor.");
        return report;
    }

    LeoNeighborIpNetTable2 *table = nullptr;
    const DWORD result = getIpNetTable2(AF_INET, &table);
    if (result == ERROR_NOT_FOUND || result == ERROR_NO_DATA) {
        if (table)
            freeMibTable(table);
        FreeLibrary(ipHelperModule);
        return report;
    }
    if (result != NO_ERROR || !table) {
        if (table)
            freeMibTable(table);
        FreeLibrary(ipHelperModule);
        report.error = QCoreApplication::translate(
            "LeoRadar", "Windows komşu tablosu okunamadı (hata %1).").arg(result);
        return report;
    }

    for (ULONG index = 0; index < table->NumEntries; ++index) {
        const LeoNeighborIpNetRow2 &row = table->Table[index];
        if (row.Address.si_family != AF_INET
            || (request.interfaceIndex > 0
                && row.InterfaceIndex != static_cast<ULONG>(request.interfaceIndex))
            || row.PhysicalAddressLength != 6) {
            continue;
        }

        const quint32 address = ntohl(row.Address.Ipv4.sin_addr.s_addr);
        if (address == 0 || !belongsToRequest(address, request))
            continue;

        const QString mac = macAddress(row.PhysicalAddress, row.PhysicalAddressLength);
        if (mac.isEmpty()
            || !matchesNeighborInterface(address, static_cast<int>(row.InterfaceIndex),
                                         request, routeLookupFailed)) {
            continue;
        }

        const NeighborCacheState state = row.FlagBits.IsUnreachable
            ? NeighborCacheState::Unreachable : neighborStateFromWindows(row.State);
        report.observations.append(observationFor(address, mac, state, cacheReadUtc));
    }

    freeMibTable(table);
    FreeLibrary(ipHelperModule);

#elif defined(Q_OS_MACOS)
    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_LLINFO};
    size_t bufferLength = 0;
    if (::sysctl(mib, 6, nullptr, &bufferLength, nullptr, 0) < 0) {
        report.error = QCoreApplication::translate("LeoRadar", "macOS ARP tablosu boyutu alınamadı: %1")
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
            report.error = QCoreApplication::translate("LeoRadar", "macOS ARP tablosu okunamadı: %1")
                               .arg(QString::fromLocal8Bit(std::strerror(errno)));
            return report;
        }
        if (::sysctl(mib, 6, nullptr, &bufferLength, nullptr, 0) < 0) {
            report.error = QCoreApplication::translate("LeoRadar", "macOS ARP tablosu yeniden boyutlandırılamadı.");
            return report;
        }
    }
    if (!readSucceeded) {
        report.error = QCoreApplication::translate("LeoRadar", "macOS ARP tablosu tutarlı biçimde okunamadı.");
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

        if (destination && linkLayer && linkLayer->sdl_alen == 6) {
            const quint32 address = ntohl(destination->sin_addr.s_addr);
            const auto *linkBytes = reinterpret_cast<const unsigned char *>(
                reinterpret_cast<const char *>(linkLayer)
                + offsetof(sockaddr_dl, sdl_data) + linkLayer->sdl_nlen);
            const QString mac = macAddress(linkBytes, linkLayer->sdl_alen);
            if (address != 0 && belongsToRequest(address, request) && !mac.isEmpty()
                && matchesNeighborInterface(address, linkLayer->sdl_index,
                                             request, routeLookupFailed))
                report.observations.append(observationFor(
                    address, mac, NeighborCacheState::Unknown, cacheReadUtc));
        }
        offset += message->rtm_msglen;
    }
#else
    Q_UNUSED(request);
    report.error = QCoreApplication::translate("LeoRadar", "Bu platformda IPv4 komşu tablosu desteği bulunmuyor.");
#endif

    if (routeLookupFailed && report.observations.isEmpty() && report.error.isEmpty()) {
        report.error = QCoreApplication::translate(
            "LeoRadar", "Hedef için çıkış ağ arayüzü belirlenemedi; MAC zenginleştirmesi atlandı.");
    }
    return report;
}
