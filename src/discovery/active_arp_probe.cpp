#include "active_arp_probe.h"
#include <QCoreApplication>

#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QNetworkInterface>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>

#ifdef Q_OS_LINUX
#include <arpa/inet.h>
#include <cerrno>
#include <linux/if_arp.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
constexpr int kCancellationPollMs = 50;
constexpr int kMaximumTimeoutMs = NetworkScanner::MaximumTimeoutMs;

bool isCancelled(const NetworkScanner::CancelCheck &callback)
{
    if (!callback)
        return false;
    try {
        return callback();
    } catch (...) {
        return true;
    }
}

quint32 prefixMask(int prefixLength)
{
    return prefixLength > 0 && prefixLength <= 32
        ? 0xFFFFFFFFu << (32 - prefixLength)
        : 0u;
}

bool parseMac(const QString &text, std::array<unsigned char, 6> &bytes)
{
    const QStringList octets = text.split(':');
    if (octets.size() != 6)
        return false;

    for (qsizetype index = 0; index < 6; ++index) {
        bool ok = false;
        const uint value = octets.at(index).toUInt(&ok, 16);
        if (!ok || value > 0xFFu)
            return false;
        bytes[static_cast<size_t>(index)] = static_cast<unsigned char>(value);
    }

    return (bytes[0] & 0x01u) == 0u
        && std::any_of(bytes.cbegin(), bytes.cend(),
                       [](unsigned char value) { return value != 0; });
}

QString formatMac(const unsigned char *bytes)
{
    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg(static_cast<uint>(bytes[0]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[1]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[2]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[3]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[4]), 2, 16, QLatin1Char('0'))
        .arg(static_cast<uint>(bytes[5]), 2, 16, QLatin1Char('0'))
        .toLower();
}

#ifdef Q_OS_LINUX
struct __attribute__((packed)) ArpEthernetFrame
{
    unsigned char destinationMac[6];
    unsigned char sourceMac[6];
    quint16 etherType;
    quint16 hardwareType;
    quint16 protocolType;
    unsigned char hardwareLength;
    unsigned char protocolLength;
    quint16 operation;
    unsigned char senderMac[6];
    quint32 senderIp;
    unsigned char targetMac[6];
    quint32 targetIp;
};
static_assert(sizeof(ArpEthernetFrame) == 42);

bool sameMac(const unsigned char *left, const unsigned char *right)
{
    return std::memcmp(left, right, 6) == 0;
}
#endif
}

ArpProbeResult ActiveArpProbe::run(
    const ScanRequest &request,
    const QString &targetIp,
    int timeoutMs,
    const NetworkScanner::CancelCheck &shouldCancel)
{
    using Outcome = ArpProbeResult::Outcome;

    if (isCancelled(shouldCancel))
        return {Outcome::Cancelled, {}, {}};

    QString validationError;
    if (!NetworkScanner::validateRequest(request, validationError))
        return {Outcome::Failed, {}, validationError};

    if (request.interfaceIndex <= 0)
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "Aktif ARP keşfi için belirli bir ağ arayüzü seçilmelidir.")};

    if (timeoutMs < NetworkScanner::MinimumTimeoutMs || timeoutMs > kMaximumTimeoutMs)
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "ARP zaman aşımı 100–10000 ms arasında olmalıdır.")};

    QHostAddress targetAddress;
    if (!targetAddress.setAddress(targetIp.trimmed())
        || targetAddress.protocol() != QAbstractSocket::IPv4Protocol
        || targetAddress.isNull() || targetAddress.isLoopback()
        || targetAddress.isMulticast() || targetAddress == QHostAddress::AnyIPv4
        || targetAddress == QHostAddress::Broadcast) {
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "ARP hedefi geçerli bir tek noktaya yayın IPv4 adresi olmalıdır.")};
    }

    const quint32 mask = prefixMask(request.prefixLength);
    const quint32 network = request.network.toIPv4Address() & mask;
    const quint32 target = targetAddress.toIPv4Address();
    const quint32 broadcast = network | ~mask;
    if ((target & mask) != network || target == network || target == broadcast)
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "ARP hedefi seçilen tarama ağının kullanılabilir bir host adresi olmalıdır.")};

    const QNetworkInterface interface =
        QNetworkInterface::interfaceFromIndex(request.interfaceIndex);
    if (!interface.isValid()
        || !interface.flags().testFlag(QNetworkInterface::IsUp)
        || !interface.flags().testFlag(QNetworkInterface::IsRunning)
        || interface.flags().testFlag(QNetworkInterface::IsLoopBack)) {
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "Seçilen ağ arayüzü etkin ve kullanılabilir değil.")};
    }

    const auto addressEntries = interface.addressEntries();
    bool localAddressFound = false;
    for (const QNetworkAddressEntry &entry : addressEntries) {
        if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
            continue;
        if ((entry.ip().toIPv4Address() & mask) == network) {
            localAddressFound = true;
            break;
        }
    }
    if (!localAddressFound)
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "Seçilen arayüzün IPv4 adresi hedef tarama ağıyla eşleşmiyor.")};

    if (std::any_of(addressEntries.cbegin(), addressEntries.cend(),
                    [&target](const QNetworkAddressEntry &entry) {
                        return entry.ip().protocol() == QAbstractSocket::IPv4Protocol
                            && entry.ip().toIPv4Address() == target;
                    })) {
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "Yerel arayüzün kendi IPv4 adresine ARP sorgusu gönderilemez.")};
    }

#ifndef Q_OS_LINUX
    Q_UNUSED(target);
    return {Outcome::Failed, {},
            QCoreApplication::translate("LeoRadar", "Aktif ARP keşfi bu platformda henüz desteklenmiyor; mevcut komşu tablosu okunabilir.")};
#else
    std::array<unsigned char, 6> localMac{};
    if (!parseMac(interface.hardwareAddress(), localMac))
        return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "Seçilen arayüzün geçerli bir unicast MAC adresi yok.")};

    const int socketFd = ::socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, htons(ETH_P_ARP));
    if (socketFd < 0) {
        return {Outcome::Failed, {},
                QString(QCoreApplication::translate("LeoRadar", "Aktif ARP soketi açılamadı (CAP_NET_RAW gerekebilir): %1"))
                    .arg(QString::fromLocal8Bit(std::strerror(errno)))};
    }

    sockaddr_ll localSocketAddress{};
    localSocketAddress.sll_family = AF_PACKET;
    localSocketAddress.sll_protocol = htons(ETH_P_ARP);
    localSocketAddress.sll_ifindex = request.interfaceIndex;
    if (::bind(socketFd, reinterpret_cast<const sockaddr *>(&localSocketAddress),
               sizeof(localSocketAddress)) < 0) {
        const QString error = QString(QCoreApplication::translate("LeoRadar", "ARP soketi arayüze bağlanamadı: %1"))
                                  .arg(QString::fromLocal8Bit(std::strerror(errno)));
        ::close(socketFd);
        return {Outcome::Failed, {}, error};
    }

    ArpEthernetFrame requestFrame{};
    std::fill(std::begin(requestFrame.destinationMac),
              std::end(requestFrame.destinationMac), 0xFF);
    std::copy(localMac.cbegin(), localMac.cend(), requestFrame.sourceMac);
    requestFrame.etherType = htons(ETH_P_ARP);
    requestFrame.hardwareType = htons(ARPHRD_ETHER);
    requestFrame.protocolType = htons(ETH_P_IP);
    requestFrame.hardwareLength = 6;
    requestFrame.protocolLength = 4;
    requestFrame.operation = htons(ARPOP_REQUEST);
    std::copy(localMac.cbegin(), localMac.cend(), requestFrame.senderMac);

    quint32 localIp = 0;
    for (const QNetworkAddressEntry &entry : addressEntries) {
        if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol
            && (entry.ip().toIPv4Address() & mask) == network) {
            localIp = htonl(entry.ip().toIPv4Address());
            break;
        }
    }
    requestFrame.senderIp = localIp;
    requestFrame.targetIp = htonl(target);

    sockaddr_ll destination{};
    destination.sll_family = AF_PACKET;
    destination.sll_protocol = htons(ETH_P_ARP);
    destination.sll_ifindex = request.interfaceIndex;
    destination.sll_halen = 6;
    std::fill(std::begin(destination.sll_addr),
              std::end(destination.sll_addr), 0xFF);

    const ssize_t sent = ::sendto(socketFd, &requestFrame, sizeof(requestFrame), 0,
                                  reinterpret_cast<const sockaddr *>(&destination),
                                  sizeof(destination));
    if (sent != static_cast<ssize_t>(sizeof(requestFrame))) {
        const QString error = QString(QCoreApplication::translate("LeoRadar", "ARP isteği gönderilemedi: %1"))
                                  .arg(QString::fromLocal8Bit(std::strerror(errno)));
        ::close(socketFd);
        return {Outcome::Failed, {}, error};
    }

    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed() < timeoutMs) {
        if (isCancelled(shouldCancel)) {
            ::close(socketFd);
            return {Outcome::Cancelled, {}, {}};
        }

        const int remaining = timeoutMs - static_cast<int>(elapsed.elapsed());
        pollfd descriptor{socketFd, POLLIN, 0};
        const int pollResult = ::poll(&descriptor, 1,
                                      qMax(1, qMin(remaining, kCancellationPollMs)));
        if (pollResult < 0) {
            if (errno == EINTR)
                continue;
            const QString error = QString(QCoreApplication::translate("LeoRadar", "ARP yanıtı beklenirken soket hatası oluştu: %1"))
                                      .arg(QString::fromLocal8Bit(std::strerror(errno)));
            ::close(socketFd);
            return {Outcome::Failed, {}, error};
        }
        if (pollResult == 0)
            continue;
        if ((descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
            ::close(socketFd);
            return {Outcome::Failed, {}, QCoreApplication::translate("LeoRadar", "ARP soketi beklenmedik biçimde kapandı.")};
        }
        if ((descriptor.revents & POLLIN) == 0)
            continue;

        alignas(ArpEthernetFrame) unsigned char buffer[2048]{};
        sockaddr_ll sender{};
        socklen_t senderLength = sizeof(sender);
        const ssize_t received = ::recvfrom(
            socketFd, buffer, sizeof(buffer), 0,
            reinterpret_cast<sockaddr *>(&sender), &senderLength);
        if (received < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                continue;
            const QString error = QString(QCoreApplication::translate("LeoRadar", "ARP yanıtı okunamadı: %1"))
                                      .arg(QString::fromLocal8Bit(std::strerror(errno)));
            ::close(socketFd);
            return {Outcome::Failed, {}, error};
        }
        if (received < static_cast<ssize_t>(sizeof(ArpEthernetFrame))
            || sender.sll_ifindex != request.interfaceIndex)
            continue;

        const auto *reply = reinterpret_cast<const ArpEthernetFrame *>(buffer);
        if (ntohs(reply->etherType) != ETH_P_ARP
            || ntohs(reply->hardwareType) != ARPHRD_ETHER
            || ntohs(reply->protocolType) != ETH_P_IP
            || reply->hardwareLength != 6 || reply->protocolLength != 4
            || ntohs(reply->operation) != ARPOP_REPLY
            || ntohl(reply->senderIp) != target
            || ntohl(reply->targetIp) != ntohl(localIp)
            || !sameMac(reply->targetMac, localMac.data())
            || !sameMac(reply->sourceMac, reply->senderMac)
            || (reply->senderMac[0] & 0x01u) != 0u
            || std::all_of(std::begin(reply->senderMac), std::end(reply->senderMac),
                           [](unsigned char value) { return value == 0; }))
            continue;

        DeviceObservation observation;
        observation.address = targetAddress;
        observation.method = DiscoveryMethod::Arp;
        observation.provider = DiscoveryProvider::ActiveArp;
        observation.macAddress = formatMac(reply->senderMac);
        observation.reachable = true;
        observation.observedUtc = QDateTime::currentDateTimeUtc();
        ::close(socketFd);
        return {Outcome::Found, observation, {}};
    }

    ::close(socketFd);
    return {Outcome::NoResponse, {}, {}};
#endif
}
