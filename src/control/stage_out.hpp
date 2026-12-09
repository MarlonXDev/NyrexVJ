#pragma once

#include "control/osc.hpp"
#include "control/udp_socket.hpp"
#include "core/stage.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

enum class StageTest { Off = 0, Full = 1, Ramp = 2, Chase = 3, Single = 4, Sector = 5, Corners = 6 };

struct StageTestParams {
    int universe = 1;
    int channel = 1;
    int sector = 1;
    int value = 255;

    bool operator==(const StageTestParams& other) const = default;
};

class StageOutput {
public:
    void configure(const DmxConfig& dmx, const VrchatConfig& vrchat);
    void update(double dt, const SourceFunction& source);
    void stop();
    void setTest(StageTest test) { test_ = test; }
    StageTest test() const { return test_; }
    void setTestParams(const StageTestParams& params);
    const StageTestParams& testParams() const { return testParams_; }

    const DmxUniverses& universes() const { return universes_; }
    const std::uint8_t* vrslGrid() const { return grid_.data(); }
    bool artnetSending() const { return artnetSocket_.isOpen(); }
    bool sacnSending() const { return sacnSockets_[0].isOpen(); }
    const std::string& sacnError() const { return sacnError_; }
    unsigned long long sacnPackets() const { return sacnPackets_; }
    bool vrchatSending() const { return vrchatSocket_.isOpen(); }
    const std::string& artnetError() const { return artnetError_; }
    const std::string& vrchatError() const { return vrchatError_; }
    unsigned long long artnetPackets() const { return artnetPackets_; }
    unsigned long long vrchatPackets() const { return vrchatPackets_; }
    std::vector<OscMessage> composeVrchat(const SourceFunction& source, bool refresh);

private:
    struct Memory {
        float lastFloat = -1.0f;
        int lastInt = -1;
        int lastBool = -1;
    };

    void computeUniverses(double dt, const SourceFunction& source);
    void sendArtnet();
    void sendSacn();
    void sendVrchat(const SourceFunction& source);
    bool universeUsed(int index) const;

    DmxConfig dmx_;
    VrchatConfig vrchat_;
    bool configured_ = false;
    StageTest test_ = StageTest::Off;
    StageTestParams testParams_;
    DmxUniverses universes_{};
    std::vector<std::uint8_t> grid_ = std::vector<std::uint8_t>(kVrslCells, 0);
    UdpSocket artnetSocket_;
    UdpSocket vrchatSocket_;
    UdpSocket sacnSockets_[kDmxUniverses];
    std::string sacnError_;
    unsigned long long sacnPackets_ = 0;
    double sacnAccumulator_ = 0.0;
    std::uint8_t sacnSequence_[kDmxUniverses] = {0, 0, 0, 0};
    std::uint8_t cid_[16] = {};
    std::string artnetError_;
    std::string vrchatError_;
    unsigned long long artnetPackets_ = 0;
    unsigned long long vrchatPackets_ = 0;
    double artnetAccumulator_ = 0.0;
    double vrchatAccumulator_ = 0.0;
    double vrchatRefresh_ = 0.0;
    double chaseClock_ = 0.0;
    std::uint8_t sequence_[kDmxUniverses] = {0, 0, 0, 0};
    std::vector<Memory> memory_;
};

}
