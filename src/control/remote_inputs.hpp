#pragma once

#include "control/body_motion.hpp"
#include "control/control_targets.hpp"
#include "control/osc.hpp"
#include "control/udp_socket.hpp"
#include "core/remote_input.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxLearnAddresses = 256;

struct RemoteLearned {
    std::string address;
    int argument = 0;
    float low = 0.0f;
    float high = 0.0f;
};

class RemoteInputs {
public:
    void configure(const RemoteInputConfig& config);
    void take(const OscMessage& message, double now, ControlRouter& router);
    void update(double now, ControlRouter& router);
    void close();

    const std::array<float, kRemoteInputs>& values() const { return values_; }
    bool raw(int slot, float& out) const;
    bool listening() const { return socket_.isOpen(); }
    const std::string& error() const { return error_; }
    unsigned long long packets() const { return packets_; }
    const BodyMotion& body() const { return body_; }
    bool bodySeen() const { return body_.bodySeen(now_); }

    void startLearn(int slot);
    void cancelLearn() { learnSlot_ = -1; }
    int learnSlot() const { return learnSlot_; }
    bool learned(RemoteLearned& best) const;

private:
    struct Slot {
        bool known = false;
        float raw = 0.0f;
        float written = -1.0f;
    };

    void openSocket();
    void observe(const OscMessage& message);
    static bool numeric(const OscArgument& argument, float& value);

    RemoteInputConfig config_;
    bool configured_ = false;
    std::array<Slot, kRemoteInputs> slots_{};
    std::array<float, kRemoteInputs> values_{};
    BodyMotion body_;
    UdpSocket socket_;
    std::string error_;
    std::vector<OscMessage> parsed_;
    std::vector<RemoteLearned> candidates_;
    int learnSlot_ = -1;
    unsigned long long packets_ = 0;
    double now_ = 0.0;
    double retryAt_ = 0.0;
};

}
