#pragma once

#include "control/osc.hpp"
#include "control/udp_socket.hpp"
#include "core/dmx_input.hpp"
#include "core/stage.hpp"
#include "core/vrchat_chat.hpp"

#include <array>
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

struct StageLight {
    bool pictureDark = false;
    bool lightDark = false;
    double now = 0.0;
    const DmxInputTable* input = nullptr;
};

class StageOutput {
public:
    StageOutput();
    ~StageOutput();
    StageOutput(const StageOutput&) = delete;
    StageOutput& operator=(const StageOutput&) = delete;

    void setLight(const StageLight& light) { light_ = light; }
    void setQuiet(bool quiet);
    bool quiet() const { return quiet_; }
    bool dark() const { return light_.lightDark || (light_.pictureDark && dmx_.blackoutLight); }
    const DmxCid& cid() const { return cid_; }
    const DmxInputMixer& input() const { return mixer_; }
    void configure(const DmxConfig& dmx, const VrchatConfig& vrchat);
    void update(double dt, const SourceFunction& source);
    void stop();
    void setTest(StageTest test) { test_ = test; }
    StageTest test() const { return test_; }
    void setTestParams(const StageTestParams& params);
    const StageTestParams& testParams() const { return testParams_; }

    const DmxUniverses& universes() const { return universes_; }
    const DmxUniverses& sentUniverses() const { return sent_; }
    const std::uint8_t* strip() const { return strip_.data(); }
    bool artnetSending() const { return artnetSocket_.isOpen() && !quiet_; }
    int artnetLocalPort() const { return artnetSocket_.localPort(); }
    bool sacnSending() const { return sacnOpen_ && !quiet_; }
    const std::string& sacnError() const { return sacnError_; }
    unsigned long long sacnPackets() const { return sacnPackets_; }
    bool vrchatSending() const { return vrchatSocket_.isOpen(); }
    const std::string& artnetError() const { return artnetError_; }
    const std::string& vrchatError() const { return vrchatError_; }
    unsigned long long artnetPackets() const { return artnetPackets_; }
    unsigned long long vrchatPackets() const { return vrchatPackets_; }
    std::vector<OscMessage> composeVrchat(const SourceFunction& source, bool refresh);
    bool wantsChat() const;
    void setChat(const std::string& text);
    const std::string& chatShown() const { return chat_.shown(); }

private:
    struct Memory {
        float lastFloat = -1.0f;
        int lastInt = -1;
        int lastBool = -1;
    };

    void openArtnet();
    void openSacn();
    void reopenLost(double dt);
    void computeUniverses(double dt, const SourceFunction& source);
    void sendArtnet();
    void sendSacn();
    void sendArtnetUniverse(size_t index, const std::uint8_t* data);
    void sendSacnUniverse(size_t index, const std::uint8_t* data, bool terminated);
    void endArtnet(size_t index);
    void endSacn(size_t index);
    void closeArtnet();
    void closeSacn();
    void sendVrchat(const SourceFunction& source);
    void openVrchat();
    void updateChat();
    bool sendChat(const std::string& text);
    void clearChat();
    bool universeUsed(int index) const;

    DmxConfig dmx_;
    VrchatConfig vrchat_;
    bool configured_ = false;
    bool quiet_ = false;
    StageTest test_ = StageTest::Off;
    StageTestParams testParams_;
    StageLight light_;
    DmxInputMixer mixer_;
    DmxUniverses own_{};
    DmxUniverses universes_{};
    DmxUniverses sent_{};
    std::vector<std::uint8_t> strip_ = std::vector<std::uint8_t>(static_cast<size_t>(kVrslCells) * kVrslColors, 0);
    UdpSocket artnetSocket_;
    UdpSocket vrchatSocket_;
    std::array<UdpSocket, kDmxUniverses> sacnSockets_;
    std::array<bool, kDmxUniverses> artnetActive_{};
    std::array<bool, kDmxUniverses> sacnActive_{};
    bool sacnOpen_ = false;
    bool artnetFailed_ = false;
    bool sacnFailed_ = false;
    double lostFor_ = 0.0;
    std::string sacnError_;
    unsigned long long sacnPackets_ = 0;
    double sacnAccumulator_ = 0.0;
    std::array<std::uint8_t, kDmxUniverses> sacnSequence_{};
    DmxCid cid_{};
    std::string artnetError_;
    std::string vrchatError_;
    unsigned long long artnetPackets_ = 0;
    unsigned long long vrchatPackets_ = 0;
    double artnetAccumulator_ = 0.0;
    double vrchatAccumulator_ = 0.0;
    double vrchatRefresh_ = 0.0;
    double chaseClock_ = 0.0;
    std::array<std::uint8_t, kDmxUniverses> sequence_{};
    std::vector<Memory> memory_;
    ChatboxClock chat_;
    std::string chatText_;
    double chatAskedAt_ = -1.0e9;
};

}
