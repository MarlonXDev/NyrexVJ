#pragma once

#include "control/udp_socket.hpp"
#include "core/dmx_input.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

struct DmxReceiverConfig {
    bool artnet = false;
    int artnetPort = 6454;
    bool artnetRemote = false;
    bool sacn = false;
    std::string sacnBind;
    std::vector<int> sacnUniverses;
    std::vector<int> polledUniverses;

    bool operator==(const DmxReceiverConfig&) const = default;
};

class DmxReceiver {
public:
    using ArtHandler = std::function<void(const std::uint8_t*, size_t)>;

    void configure(const DmxReceiverConfig& config);
    void update(double now, const ArtHandler& handler);
    void close();

    bool artnetOpen() const { return artSocket_.isOpen(); }
    int artnetPort() const { return artSocket_.localPort(); }
    const std::string& artnetError() const { return artError_; }
    bool sacnOpen() const { return sacnSocket_.isOpen(); }
    const std::string& sacnError() const { return sacnError_; }

    unsigned long long artPackets() const { return artPackets_; }
    unsigned long long sacnPackets() const { return sacnPackets_; }
    unsigned long long rejected() const { return rejected_; }
    unsigned long long pollsAnswered() const { return polls_; }
    const DmxInputTable& table() const { return table_; }
    DmxInputTable& table() { return table_; }
    void setOwnCid(const DmxCid& cid) { ownCid_ = cid; }
    void setOwnPorts(std::vector<int> ports) { ownPorts_ = std::move(ports); }

private:
    void openArtnet();
    void openSacn();
    void joinGroups();
    void keepGroups(double now);
    void readArtnet(double now, const ArtHandler& handler);
    void readSacn(double now);
    void answerPoll(std::uint32_t address, std::uint16_t port);
    bool sentHere(std::uint32_t address, std::uint16_t port);

    DmxReceiverConfig config_;
    bool configured_ = false;
    UdpSocket artSocket_;
    UdpSocket sacnSocket_;
    std::vector<std::uint32_t> joined_;
    std::string artError_;
    std::string sacnError_;
    double retryAt_ = 0.0;
    double joinAt_ = 0.0;
    double sacnHeard_ = 0.0;
    DmxInputTable table_;
    DmxCid ownCid_{};
    std::vector<int> ownPorts_;
    std::uint32_t ownAddress_ = 0;
    unsigned long long artPackets_ = 0;
    unsigned long long sacnPackets_ = 0;
    unsigned long long rejected_ = 0;
    unsigned long long polls_ = 0;
};

}
