#include "control/udp_socket.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace nvj {

struct UdpSocket::Impl {
    int handle = -1;
    sockaddr_in target{};
    bool hasTarget = false;
};

UdpSocket::UdpSocket() : impl_(std::make_unique<Impl>()) {}

UdpSocket::~UdpSocket() {
    close();
}

bool UdpSocket::open(int port, bool allowRemote, std::string& error) {
    close();
    if (port < 1 || port > 65535) {
        error = "The OSC port must be between 1 and 65535";
        return false;
    }
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        error = "Could not create the OSC socket";
        return false;
    }
    const int enable = 1;
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
#ifdef SO_REUSEPORT
#ifdef __APPLE__
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEPORT, &enable, sizeof(enable));
#endif
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(allowRemote ? INADDR_ANY : INADDR_LOOPBACK);
    if (::bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(handle);
        error = "Could not open the OSC port, it may be in use";
        return false;
    }
    const int flags = ::fcntl(handle, F_GETFL, 0);
    ::fcntl(handle, F_SETFL, flags | O_NONBLOCK);
    impl_->handle = handle;
    return true;
}

bool UdpSocket::openShared(int port, std::string& error) {
    close();
    if (port < 1 || port > 65535) {
        error = "The network port must be between 1 and 65535";
        return false;
    }
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        error = "Could not create the network socket";
        return false;
    }
    const int enable = 1;
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
#ifdef SO_REUSEPORT
#ifdef __APPLE__
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEPORT, &enable, sizeof(enable));
#endif
#endif
    ::setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &enable, sizeof(enable));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(handle);
        error = "Could not open the network port, it may be in use";
        return false;
    }
    const int flags = ::fcntl(handle, F_GETFL, 0);
    ::fcntl(handle, F_SETFL, flags | O_NONBLOCK);
    impl_->handle = handle;
    return true;
}

bool UdpSocket::openExclusive(int port, bool allowRemote, std::string& error) {
    close();
    if (port < 0 || port > 65535) {
        error = "The network port must be between 0 and 65535";
        return false;
    }
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        error = "Could not create the network socket";
        return false;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(allowRemote ? INADDR_ANY : INADDR_LOOPBACK);
    if (::bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(handle);
        error = "Could not open the network port, it may be in use";
        return false;
    }
    const int flags = ::fcntl(handle, F_GETFL, 0);
    ::fcntl(handle, F_SETFL, flags | O_NONBLOCK);
    impl_->handle = handle;
    return true;
}

int UdpSocket::localPort() const {
    if (impl_->handle < 0) {
        return 0;
    }
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    if (::getsockname(impl_->handle, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        return 0;
    }
    return ntohs(address.sin_port);
}

int UdpSocket::receiveFrom(unsigned char* buffer, int capacity, std::uint32_t& address, std::uint16_t& port) {
    if (impl_->handle < 0) {
        return -1;
    }
    sockaddr_in from{};
    socklen_t length = sizeof(from);
    const ssize_t count = ::recvfrom(impl_->handle, buffer, static_cast<size_t>(capacity), 0, reinterpret_cast<sockaddr*>(&from), &length);
    if (count < 0) {
        return 0;
    }
    address = ntohl(from.sin_addr.s_addr);
    port = ntohs(from.sin_port);
    return static_cast<int>(count);
}

bool UdpSocket::sendTo(std::uint32_t address, std::uint16_t port, const unsigned char* data, int size) {
    if (impl_->handle < 0 || size <= 0) {
        return false;
    }
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    target.sin_addr.s_addr = htonl(address);
    const ssize_t sent = ::sendto(impl_->handle, data, static_cast<size_t>(size), 0, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
    return sent == size;
}

bool UdpSocket::allowBroadcast() {
    if (impl_->handle < 0) {
        return false;
    }
    int on = 1;
    return ::setsockopt(impl_->handle, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on)) == 0;
}

bool UdpSocket::parseIpv4(const std::string& host, std::uint32_t& address) {
    const std::string literal = host == "localhost" ? std::string("127.0.0.1") : host;
    in_addr parsed{};
    if (::inet_pton(AF_INET, literal.c_str(), &parsed) != 1) {
        return false;
    }
    address = ntohl(parsed.s_addr);
    return true;
}

void UdpSocket::close() {
    if (impl_->handle >= 0) {
        ::close(impl_->handle);
        impl_->handle = -1;
    }
    impl_->hasTarget = false;
}

bool UdpSocket::connectTo(const std::string& host, int port, std::string& error) {
    close();
    if (port < 1 || port > 65535) {
        error = "The OSC output port must be between 1 and 65535";
        return false;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    const std::string literal = host == "localhost" ? std::string("127.0.0.1") : host;
    if (::inet_pton(AF_INET, literal.c_str(), &address.sin_addr) != 1) {
        error = "The OSC output address must be an IPv4 address or localhost";
        return false;
    }
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        error = "Could not create the OSC output socket";
        return false;
    }
    const int flags = ::fcntl(handle, F_GETFL, 0);
    ::fcntl(handle, F_SETFL, flags | O_NONBLOCK);
    const int broadcast = 1;
    ::setsockopt(handle, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));
    impl_->handle = handle;
    impl_->target = address;
    impl_->hasTarget = true;
    return true;
}

bool UdpSocket::connectFrom(const std::string& host, int port, const std::string& localIp, std::string& error) {
    if (!connectTo(host, port, error)) {
        return false;
    }
    if (localIp.empty()) {
        return true;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = 0;
    if (::inet_pton(AF_INET, localIp.c_str(), &local.sin_addr) != 1 || ::bind(impl_->handle, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) != 0) {
        close();
        error = "The network card " + localIp + " cannot be used";
        return false;
    }
    ::setsockopt(impl_->handle, IPPROTO_IP, IP_MULTICAST_IF, &local.sin_addr, sizeof(local.sin_addr));
    return true;
}

std::vector<std::string> UdpSocket::localIpv4Addresses() {
    std::vector<std::string> result;
    ifaddrs* list = nullptr;
    if (::getifaddrs(&list) != 0) {
        return result;
    }
    for (ifaddrs* it = list; it != nullptr; it = it->ifa_next) {
        if (it->ifa_addr == nullptr || it->ifa_addr->sa_family != AF_INET) {
            continue;
        }
        char text[INET_ADDRSTRLEN] = {};
        const sockaddr_in* in = reinterpret_cast<const sockaddr_in*>(it->ifa_addr);
        if (::inet_ntop(AF_INET, &in->sin_addr, text, sizeof(text)) != nullptr && std::find(result.begin(), result.end(), text) == result.end()) {
            result.push_back(text);
        }
    }
    ::freeifaddrs(list);
    return result;
}

std::uint32_t UdpSocket::localAddressTowards(std::uint32_t remote) {
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        return 0;
    }
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(6454);
    target.sin_addr.s_addr = htonl(remote);
    sockaddr_in local{};
    socklen_t length = sizeof(local);
    const bool found = ::connect(handle, reinterpret_cast<const sockaddr*>(&target), sizeof(target)) == 0 && ::getsockname(handle, reinterpret_cast<sockaddr*>(&local), &length) == 0;
    ::close(handle);
    return found ? ntohl(local.sin_addr.s_addr) : 0;
}

bool UdpSocket::joinGroup(std::uint32_t group, const std::string& localIp) {
    ip_mreq request{};
    request.imr_multiaddr.s_addr = htonl(group);
    request.imr_interface.s_addr = htonl(INADDR_ANY);
    if (impl_->handle < 0 || (!localIp.empty() && ::inet_pton(AF_INET, localIp.c_str(), &request.imr_interface) != 1)) {
        return false;
    }
    return ::setsockopt(impl_->handle, IPPROTO_IP, IP_ADD_MEMBERSHIP, &request, sizeof(request)) == 0;
}

bool UdpSocket::leaveGroup(std::uint32_t group, const std::string& localIp) {
    ip_mreq request{};
    request.imr_multiaddr.s_addr = htonl(group);
    request.imr_interface.s_addr = htonl(INADDR_ANY);
    if (impl_->handle < 0 || (!localIp.empty() && ::inet_pton(AF_INET, localIp.c_str(), &request.imr_interface) != 1)) {
        return false;
    }
    return ::setsockopt(impl_->handle, IPPROTO_IP, IP_DROP_MEMBERSHIP, &request, sizeof(request)) == 0;
}

bool UdpSocket::send(const unsigned char* data, int size) {
    if (impl_->handle < 0 || !impl_->hasTarget || size <= 0) {
        return false;
    }
    const ssize_t sent = ::sendto(impl_->handle, data, static_cast<size_t>(size), 0, reinterpret_cast<const sockaddr*>(&impl_->target), sizeof(impl_->target));
    return sent == size;
}

bool UdpSocket::isOpen() const {
    return impl_->handle >= 0;
}

bool UdpSocket::sendLoopback(int port, const unsigned char* data, int size) {
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) {
        return false;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const ssize_t sent = ::sendto(handle, data, static_cast<size_t>(size), 0, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    ::close(handle);
    return sent == size;
}

int UdpSocket::receive(unsigned char* buffer, int capacity) {
    if (impl_->handle < 0) {
        return -1;
    }
    const ssize_t count = ::recvfrom(impl_->handle, buffer, static_cast<size_t>(capacity), 0, nullptr, nullptr);
    return count < 0 ? 0 : static_cast<int>(count);
}

}
