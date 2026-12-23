#pragma once

#include "control/control_targets.hpp"
#include "control/midi_map.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kDmxInChannels = 512;
constexpr int kDmxInMaxUniverse = 32767;
constexpr int kDmxInMaxUniverses = 16;
constexpr int kDmxInDefaultPort = 6454;
constexpr int kDmxInLearnStep = 6;
constexpr size_t kDmxInMaxBindings = 256;
constexpr size_t kDmxInMaxFileBytes = 256u * 1024u;
constexpr int kDmxInVersion = 1;
constexpr const char* kDmxInFormat = "nyrexvj-dmx-input";

struct ArtDmxFrame {
    int universe = 0;
    int sequence = 0;
    int length = 0;
    const std::uint8_t* data = nullptr;
};

struct DmxBinding {
    int universe = 0;
    int channel = 1;
    bool wide = false;
    std::string target;
    float low = 0.0f;
    float high = 1.0f;
    bool operator==(const DmxBinding&) const = default;
};

struct DmxUniverseData {
    int universe = -1;
    int length = 0;
    std::array<std::uint8_t, kDmxInChannels> data{};
};

struct DmxIssue {
    bool error = false;
    int binding = -1;
    std::string text;
    std::string detail;
};

struct DmxSender {
    std::string name;
    bool enabled = false;
    std::string host;
    int port = 0;
};

struct DmxApplyResult {
    int matched = 0;
    int changed = 0;
};

bool parseArtDmx(const std::uint8_t* data, size_t size, ArtDmxFrame& frame);
bool isArtPoll(const std::uint8_t* data, size_t size);
std::vector<std::uint8_t> buildArtPollReply(std::uint32_t ip, const std::string& shortName, const std::string& longName, const std::vector<int>& universes, int page = 1);
std::vector<std::vector<std::uint8_t>> buildArtPollReplies(std::uint32_t ip, const std::string& shortName, const std::string& longName, const std::vector<int>& universes);

class DmxBank {
public:
    bool store(const ArtDmxFrame& frame);
    const DmxUniverseData* find(int universe) const;
    size_t universeCount() const { return universes_.size(); }
    unsigned long long ignored() const { return ignored_; }
    void clear();

private:
    std::vector<DmxUniverseData> universes_;
    unsigned long long ignored_ = 0;
};

int dmxFirstMovement(const DmxUniverseData* previous, const ArtDmxFrame& frame, int step);
int dmxRawValue(const DmxBinding& binding, const ArtDmxFrame& frame);
std::vector<char> dmxBlockedBindings(const std::vector<DmxBinding>& bindings);
DmxApplyResult applyDmxFrame(const std::vector<DmxBinding>& bindings, const std::vector<char>& blocked, std::vector<int>& last, const ArtDmxFrame& frame, ControlRouter& router);

bool dmxBindingValid(const DmxBinding& binding);
std::string describeDmxBinding(const DmxBinding& binding);
std::vector<DmxIssue> dmxBindingIssues(const std::vector<DmxBinding>& bindings, const std::vector<MidiBinding>& midi);
int dmxBlockingBinding(const std::vector<DmxBinding>& bindings, const DmxBinding& candidate, int ignoreIndex);
bool dmxHostIsThisComputer(const std::string& host);
bool dmxHostIsBroadcast(const std::string& host);
std::vector<DmxIssue> dmxLoopIssues(bool inputEnabled, int inputPort, bool inputRemote, const std::vector<DmxSender>& senders);
bool dmxHasLoop(const std::vector<DmxIssue>& issues);

std::string dmxBindingsToJson(const std::vector<DmxBinding>& bindings);
bool dmxBindingsFromJson(const std::string& text, std::vector<DmxBinding>& bindings, int& skipped, std::string& error);

}
