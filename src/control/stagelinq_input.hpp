#pragma once

#include "control/udp_socket.hpp"
#include "core/stagelinq.hpp"

#include <string>
#include <vector>

namespace nvj {

class StageLinqInput {
public:
    bool start(int port, std::string& error);
    void stop();
    bool running() const { return socket_.isOpen(); }
    int port() const { return port_; }
    void poll(StageLinqTracker& tracker);
    unsigned long long datagrams() const { return datagrams_; }

private:
    UdpSocket socket_;
    std::vector<unsigned char> buffer_;
    int port_ = kStageLinqDiscoveryPort;
    unsigned long long datagrams_ = 0;
};

}
