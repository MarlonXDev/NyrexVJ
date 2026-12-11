#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj::mdns {

struct Service {
    std::string instance;
    std::string type = "_osc._udp";
    std::string host;
    std::uint16_t port = 0;
    std::uint32_t address = 0;
    std::vector<std::string> txt;
};

struct Question {
    std::string name;
    std::uint16_t type = 0;
};

constexpr std::uint16_t kTypeA = 1;
constexpr std::uint16_t kTypePtr = 12;
constexpr std::uint16_t kTypeTxt = 16;
constexpr std::uint16_t kTypeSrv = 33;
constexpr std::uint16_t kTypeAny = 255;
constexpr std::uint16_t kPort = 5353;
constexpr std::uint32_t kGroup = 0xE00000FBu;

std::string safeLabel(const std::string& text);
std::string serviceName(const Service& service);
std::string instanceName(const Service& service);
std::string hostName(const Service& service);
bool parseQuestions(const unsigned char* data, size_t size, std::vector<Question>& out);
bool wantsService(const std::vector<Question>& questions, const Service& service);
std::vector<unsigned char> buildAnnouncement(const Service& service, std::uint32_t ttl);
bool parseAnswerNames(const unsigned char* data, size_t size, std::vector<std::string>& names, std::uint16_t& srvPort);

class Responder {
public:
    Responder();
    ~Responder();
    Responder(const Responder&) = delete;
    Responder& operator=(const Responder&) = delete;

    bool start(const Service& service, std::string& error);
    void stop();
    void update(double dt);
    bool running() const;
    unsigned long long answered() const { return answered_; }
    const Service& service() const { return service_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Service service_;
    double clock_ = 0.0;
    double nextAnnounce_ = 0.0;
    int announcements_ = 0;
    unsigned long long answered_ = 0;
    void send(std::uint32_t ttl);
};

std::uint32_t primaryIpv4();
std::string localHostName();

}
