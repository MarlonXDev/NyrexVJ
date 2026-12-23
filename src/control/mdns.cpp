#include "control/mdns.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace nvj::mdns {

namespace {

#ifdef _WIN32
using Handle = SOCKET;
const Handle kInvalid = INVALID_SOCKET;
void closeHandle(Handle h) { ::closesocket(h); }
bool winsockUp() {
    WSADATA data{};
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}
void winsockDown() { WSACleanup(); }
#else
using Handle = int;
const Handle kInvalid = -1;
void closeHandle(Handle h) { ::close(h); }
bool winsockUp() { return true; }
void winsockDown() {}
#endif

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

void put16(std::vector<unsigned char>& out, std::uint32_t value) {
    out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
    out.push_back(static_cast<unsigned char>(value & 0xFFu));
}

void put32(std::vector<unsigned char>& out, std::uint32_t value) {
    put16(out, value >> 16);
    put16(out, value & 0xFFFFu);
}

void putName(std::vector<unsigned char>& out, const std::string& name) {
    size_t start = 0;
    while (start < name.size()) {
        size_t dot = name.find('.', start);
        if (dot == std::string::npos) {
            dot = name.size();
        }
        const size_t length = std::min<size_t>(dot - start, 63);
        out.push_back(static_cast<unsigned char>(length));
        out.insert(out.end(), name.begin() + static_cast<std::ptrdiff_t>(start), name.begin() + static_cast<std::ptrdiff_t>(start + length));
        start = dot + 1;
    }
    out.push_back(0);
}

void putInstanceName(std::vector<unsigned char>& out, const std::string& instance, const std::string& rest) {
    const size_t length = std::min<size_t>(instance.size(), 63);
    out.push_back(static_cast<unsigned char>(length));
    out.insert(out.end(), instance.begin(), instance.begin() + static_cast<std::ptrdiff_t>(length));
    putName(out, rest);
}

void record(std::vector<unsigned char>& out, std::uint16_t type, bool flush, std::uint32_t ttl, const std::vector<unsigned char>& data) {
    put16(out, type);
    put16(out, flush ? 0x8001u : 0x0001u);
    put32(out, ttl);
    put16(out, static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
}

bool readName(const unsigned char* data, size_t size, size_t& at, std::string& name) {
    name.clear();
    size_t cursor = at;
    bool jumped = false;
    int guard = 0;
    while (cursor < size && guard++ < 128) {
        const unsigned char length = data[cursor];
        if (length == 0) {
            if (!jumped) {
                at = cursor + 1;
            }
            return true;
        }
        if ((length & 0xC0u) == 0xC0u) {
            if (cursor + 1 >= size) {
                return false;
            }
            const size_t target = (static_cast<size_t>(length & 0x3Fu) << 8) | data[cursor + 1];
            if (!jumped) {
                at = cursor + 2;
            }
            jumped = true;
            if (target >= size) {
                return false;
            }
            cursor = target;
            continue;
        }
        if ((length & 0xC0u) != 0 || cursor + 1 + length > size) {
            return false;
        }
        if (!name.empty()) {
            name += '.';
        }
        name.append(reinterpret_cast<const char*>(data + cursor + 1), length);
        if (name.size() > 255) {
            return false;
        }
        cursor += 1 + length;
    }
    return false;
}

std::uint16_t read16(const unsigned char* data) {
    return static_cast<std::uint16_t>((data[0] << 8) | data[1]);
}

}

std::string safeLabel(const std::string& text) {
    std::string out;
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u) || c == '-') {
            out += c;
        } else if (c == ' ' || c == '_') {
            out += '-';
        }
        if (out.size() >= 40) {
            break;
        }
    }
    return out.empty() ? std::string("NyrexVJ") : out;
}

std::string serviceName(const Service& service) {
    return service.type + ".local";
}

std::string instanceName(const Service& service) {
    return service.instance + "." + serviceName(service);
}

std::string hostName(const Service& service) {
    return safeLabel(service.host) + ".local";
}

bool parseQuestions(const unsigned char* data, size_t size, std::vector<Question>& out) {
    out.clear();
    if (size < 12) {
        return false;
    }
    if ((data[2] & 0x80u) != 0) {
        return false;
    }
    const int count = read16(data + 4);
    size_t at = 12;
    for (int i = 0; i < count && i < 32; ++i) {
        Question question;
        if (!readName(data, size, at, question.name) || at + 4 > size) {
            return false;
        }
        question.type = read16(data + at);
        at += 4;
        out.push_back(question);
    }
    return true;
}

bool wantsService(const std::vector<Question>& questions, const Service& service) {
    const std::string type = lower(serviceName(service));
    const std::string instance = lower(instanceName(service));
    const std::string host = lower(hostName(service));
    for (const Question& question : questions) {
        const std::string name = lower(question.name);
        const bool any = question.type == kTypeAny;
        if (name == type && (question.type == kTypePtr || any)) {
            return true;
        }
        if (name == "_services._dns-sd._udp.local" && (question.type == kTypePtr || any)) {
            return true;
        }
        if (name == instance && (question.type == kTypeSrv || question.type == kTypeTxt || any)) {
            return true;
        }
        if (name == host && (question.type == kTypeA || any)) {
            return true;
        }
    }
    return false;
}

std::vector<unsigned char> buildAnnouncement(const Service& service, std::uint32_t ttl) {
    std::vector<unsigned char> out;
    put16(out, 0);
    put16(out, 0x8400u);
    put16(out, 0);
    put16(out, 4);
    put16(out, 0);
    put16(out, 0);
    putName(out, serviceName(service));
    std::vector<unsigned char> ptr;
    putInstanceName(ptr, service.instance, serviceName(service));
    record(out, kTypePtr, false, ttl, ptr);
    putInstanceName(out, service.instance, serviceName(service));
    std::vector<unsigned char> srv;
    put16(srv, 0);
    put16(srv, 0);
    put16(srv, service.port);
    putName(srv, hostName(service));
    record(out, kTypeSrv, true, ttl, srv);
    putInstanceName(out, service.instance, serviceName(service));
    std::vector<unsigned char> txt;
    if (service.txt.empty()) {
        txt.push_back(0);
    }
    for (const std::string& entry : service.txt) {
        const size_t length = std::min<size_t>(entry.size(), 255);
        txt.push_back(static_cast<unsigned char>(length));
        txt.insert(txt.end(), entry.begin(), entry.begin() + static_cast<std::ptrdiff_t>(length));
    }
    record(out, kTypeTxt, true, ttl, txt);
    putName(out, hostName(service));
    std::vector<unsigned char> a;
    put32(a, service.address);
    record(out, kTypeA, true, ttl, a);
    return out;
}

bool parseAnswerNames(const unsigned char* data, size_t size, std::vector<std::string>& names, std::uint16_t& srvPort) {
    names.clear();
    srvPort = 0;
    if (size < 12) {
        return false;
    }
    const int questions = read16(data + 4);
    const int answers = read16(data + 6);
    size_t at = 12;
    std::string name;
    for (int i = 0; i < questions; ++i) {
        if (!readName(data, size, at, name) || at + 4 > size) {
            return false;
        }
        at += 4;
    }
    for (int i = 0; i < answers; ++i) {
        if (!readName(data, size, at, name) || at + 10 > size) {
            return false;
        }
        const std::uint16_t type = read16(data + at);
        const std::uint16_t length = read16(data + at + 8);
        at += 10;
        if (at + length > size) {
            return false;
        }
        names.push_back(name);
        if (type == kTypeSrv && length >= 6) {
            srvPort = read16(data + at + 4);
        }
        at += length;
    }
    return true;
}

struct Responder::Impl {
    Handle handle = kInvalid;
};

Responder::Responder() : impl_(std::make_unique<Impl>()) {}

Responder::~Responder() {
    stop();
}

bool Responder::running() const {
    return impl_->handle != kInvalid;
}

bool Responder::start(const Service& service, std::string& error) {
    stop();
    service_ = service;
    service_.instance = utf::cut(service_.instance, 63);
    if (service_.address == 0) {
        service_.address = primaryIpv4();
    }
    if (service_.address == 0) {
        error = "No network address was found to announce";
        return false;
    }
    if (!winsockUp()) {
        error = "The network could not be used";
        return false;
    }
    Handle handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle == kInvalid) {
        winsockDown();
        error = "The announcement socket could not be opened";
        return false;
    }
    int on = 1;
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof(on));
#if !defined(_WIN32) && defined(SO_REUSEPORT)
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&on), sizeof(on));
#endif
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(kPort);
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(handle, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) != 0) {
        closeHandle(handle);
        winsockDown();
        error = "Port 5353 for announcements is not available";
        return false;
    }
    ip_mreq group{};
    group.imr_multiaddr.s_addr = htonl(kGroup);
    group.imr_interface.s_addr = htonl(INADDR_ANY);
    if (::setsockopt(handle, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&group), sizeof(group)) != 0) {
        closeHandle(handle);
        winsockDown();
        error = "The announcement group could not be joined";
        return false;
    }
    unsigned char ttl = 255;
    ::setsockopt(handle, IPPROTO_IP, IP_MULTICAST_TTL, reinterpret_cast<const char*>(&ttl), sizeof(ttl));
#ifdef _WIN32
    u_long nonBlocking = 1;
    ::ioctlsocket(handle, FIONBIO, &nonBlocking);
#else
    ::fcntl(handle, F_SETFL, ::fcntl(handle, F_GETFL, 0) | O_NONBLOCK);
#endif
    impl_->handle = handle;
    clock_ = 0.0;
    nextAnnounce_ = 0.0;
    announcements_ = 0;
    return true;
}

void Responder::stop() {
    if (impl_->handle != kInvalid) {
        send(0);
        closeHandle(impl_->handle);
        impl_->handle = kInvalid;
        winsockDown();
    }
}

void Responder::send(std::uint32_t ttl) {
    const std::vector<unsigned char> packet = buildAnnouncement(service_, ttl);
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(kPort);
    target.sin_addr.s_addr = htonl(kGroup);
    ::sendto(impl_->handle, reinterpret_cast<const char*>(packet.data()), static_cast<int>(packet.size()), 0, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
}

void Responder::update(double dt) {
    if (impl_->handle == kInvalid) {
        return;
    }
    clock_ += dt;
    if (announcements_ < 3 && clock_ >= nextAnnounce_) {
        send(120);
        ++announcements_;
        nextAnnounce_ = clock_ + static_cast<double>(1 << announcements_);
    }
    unsigned char buffer[1500];
    for (int i = 0; i < 64; ++i) {
        sockaddr_in from{};
#ifdef _WIN32
        int fromLength = sizeof(from);
#else
        socklen_t fromLength = sizeof(from);
#endif
        const auto count = ::recvfrom(impl_->handle, reinterpret_cast<char*>(buffer), static_cast<int>(sizeof(buffer)), 0, reinterpret_cast<sockaddr*>(&from), &fromLength);
        if (count <= 0) {
            break;
        }
        std::vector<Question> questions;
        if (parseQuestions(buffer, static_cast<size_t>(count), questions) && wantsService(questions, service_)) {
            send(120);
            ++answered_;
        }
    }
}

std::uint32_t primaryIpv4() {
    if (!winsockUp()) {
        return 0;
    }
    Handle handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle == kInvalid) {
        winsockDown();
        return 0;
    }
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(9);
    target.sin_addr.s_addr = htonl(0x0A000001u);
    std::uint32_t result = 0;
    if (::connect(handle, reinterpret_cast<const sockaddr*>(&target), sizeof(target)) == 0) {
        sockaddr_in local{};
#ifdef _WIN32
        int length = sizeof(local);
#else
        socklen_t length = sizeof(local);
#endif
        if (::getsockname(handle, reinterpret_cast<sockaddr*>(&local), &length) == 0) {
            result = ntohl(local.sin_addr.s_addr);
        }
    }
    closeHandle(handle);
    winsockDown();
    return result;
}

std::string localHostName() {
    if (!winsockUp()) {
        return "PC";
    }
    char buffer[256] = {};
    std::string name = ::gethostname(buffer, sizeof(buffer) - 1) == 0 ? std::string(buffer) : std::string("PC");
    winsockDown();
    const size_t dot = name.find('.');
    if (dot != std::string::npos) {
        name.resize(dot);
    }
    return name.empty() ? std::string("PC") : name;
}

}
