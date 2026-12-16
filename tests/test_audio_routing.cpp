#include "check.hpp"

#include "audio/audio_routing.hpp"
#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_output.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"
#include "core/settings.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

using namespace nvj;

namespace {

void setDataDirectory(const std::filesystem::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

void testChannels() {
    CHECK(normalizedOutputChannel(1) == 1);
    CHECK(normalizedOutputChannel(2) == 1);
    CHECK(normalizedOutputChannel(4) == 3);
    CHECK(normalizedOutputChannel(0) == 1);
    CHECK(normalizedOutputChannel(-7) == 1);
    CHECK(normalizedOutputChannel(64) == 63);
    CHECK(normalizedOutputChannel(500) == 63);
    CHECK(channelsForOutput(1) == 2);
    CHECK(channelsForOutput(5) == 6);
    CHECK(channelsForOutput(63) == 64);
    CHECK(soundOutputName(0) == "main");
    CHECK(soundOutputName(1) == "out2");
    CHECK(soundOutputName(4) == "out5");
    CHECK(soundOutputFromName("out3", 0) == 2);
    CHECK(soundOutputFromName("out9", 0) == 0);
    CHECK(soundOutputFromName("", 0) == 0);
    CHECK(clampedAudioRoute(7) == 0);
    ExtraAudioOutputConfig wild;
    wild.channel = 8;
    wild.levelDb = 99.0f;
    const ExtraAudioOutputConfig tame = sanitisedExtraOutput(wild);
    CHECK(tame.channel == 7 && tame.levelDb == kMaxStripDb);
    wild.levelDb = std::nanf("");
    CHECK(sanitisedExtraOutput(wild).levelDb == 0.0f);
}

void testRequests() {
    std::array<LayerAudioRequest, kClipAudioLayers> requests;
    for (size_t l = 0; l < requests.size(); ++l) {
        requests[l].wanted = true;
        requests[l].path = "clip" + std::to_string(l);
        requests[l].group = 2;
    }
    AudioRouteTable routes{};
    routes[1] = 1;
    routes[2] = 2;
    routes[3] = 4;
    AudioRouteUse use{};
    use[0] = true;
    use[1] = true;
    use[2] = true;
    const auto main = routedAudioRequests(requests, routes, use, 0);
    CHECK(main[0].wanted && main[1].wanted == false && main[2].wanted == false);
    CHECK(main[3].wanted);
    CHECK(main[0].group == 2);
    const auto second = routedAudioRequests(requests, routes, use, 1);
    CHECK(!second[0].wanted && second[1].wanted && !second[2].wanted && !second[3].wanted);
    CHECK(second[1].group == 0);
    const auto third = routedAudioRequests(requests, routes, use, 2);
    CHECK(third[2].wanted && !third[1].wanted);
    const auto fifth = routedAudioRequests(requests, routes, use, 4);
    int wanted = 0;
    for (const LayerAudioRequest& request : fifth) {
        wanted += request.wanted ? 1 : 0;
    }
    CHECK(wanted == 0);
    CHECK(effectiveAudioRoute(4, use) == 0);
    CHECK(effectiveAudioRoute(2, use) == 2);
}

void testMix() {
    ClipAudioMix mix;
    mix.layers[0].solo = true;
    mix.layers[1].solo = true;
    mix.layers[1].gainDb = -6.0f;
    mix.groups[0].gainDb = -3.0f;
    mix.master.gainDb = -2.0f;
    mix.fx.master.reverb.enabled = true;
    mix.fx.groups[0].delay.enabled = true;
    mix.fx.layers[1].delay.enabled = true;
    AudioRouteTable routes{};
    routes[1] = 1;
    AudioRouteUse use{};
    use[0] = true;
    use[1] = true;
    const ClipAudioMix main = routedAudioMix(mix, routes, use, 0, nullptr);
    CHECK(main.layers[0].solo && !main.layers[1].solo);
    CHECK(main.master.gainDb == -2.0f && main.fx.master.reverb.enabled);
    ExtraAudioOutputConfig extra;
    extra.levelDb = -9.0f;
    extra.mute = true;
    const ClipAudioMix second = routedAudioMix(mix, routes, use, 1, &extra);
    CHECK(!second.layers[0].solo && second.layers[1].solo);
    CHECK(second.layers[1].gainDb == -6.0f);
    CHECK(second.groups[0].gainDb == 0.0f);
    CHECK(second.master.gainDb == -9.0f && second.master.mute);
    CHECK(!second.fx.master.reverb.enabled && !second.fx.groups[0].delay.enabled);
    CHECK(second.fx.layers[1].delay.enabled);
}

void testExpand() {
    std::vector<float> stereo = {0.1f, 0.2f, 0.3f, 0.4f};
    std::vector<float> out(2 * 8, 9.0f);
    expandStereo(stereo.data(), out.data(), 2, 8, 4);
    CHECK(out[4] == 0.1f && out[5] == 0.2f && out[12] == 0.3f && out[13] == 0.4f);
    float rest = 0.0f;
    for (size_t i = 0; i < out.size(); ++i) {
        if (i != 4 && i != 5 && i != 12 && i != 13) {
            rest += std::fabs(out[i]);
        }
    }
    CHECK(rest == 0.0f);
    std::vector<float> odd(3, 9.0f);
    expandStereo(stereo.data(), odd.data(), 1, 3, 2);
    CHECK(std::fabs(odd[2] - 0.15f) < 1e-6f && odd[0] == 0.0f && odd[1] == 0.0f);
    std::vector<float> outside(4, 9.0f);
    expandStereo(stereo.data(), outside.data(), 1, 4, 7);
    CHECK(outside[0] == 0.0f && outside[3] == 0.0f);
}

class LayoutProbe final : public AudioOutput {
public:
    bool start(ClipAudioMixer& mixer, const std::string&, std::string&) override {
        mixer_ = &mixer;
        return true;
    }
    void stop() override {}
    bool running() const override { return mixer_ != nullptr; }
    double latencySeconds() const override { return 0.0; }
    std::string description() const override { return "probe"; }
    void pull(float* out, size_t frames) { renderLayout(*mixer_, out, frames); }

private:
    ClipAudioMixer* mixer_ = nullptr;
};

void testLayout() {
    ClipAudioMixer mixer;
    LayoutProbe probe;
    probe.setChannelLayout(8, 2);
    CHECK(probe.outputChannels() == 8 && probe.firstChannel() == 2);
    std::string error;
    CHECK(probe.start(mixer, std::string(), error));
    mixer.setClick(0, true, 1.0f);
    const size_t frames = 3000;
    std::vector<float> out(frames * 8, 7.0f);
    probe.pull(out.data(), frames);
    float onPair = 0.0f;
    float elsewhere = 0.0f;
    for (size_t n = 0; n < frames; ++n) {
        for (size_t c = 0; c < 8; ++c) {
            const float v = std::fabs(out[n * 8 + c]);
            if (c == 2 || c == 3) {
                onPair = std::max(onPair, v);
            } else {
                elsewhere = std::max(elsewhere, v);
            }
        }
    }
    CHECK(onPair > 0.01f);
    CHECK(elsewhere == 0.0f);
    CHECK(mixer.clicksPlayed() == 1);

    LayoutProbe wide;
    wide.setChannelLayout(200, 150);
    CHECK(wide.outputChannels() == kMaxOutputChannels && wide.firstChannel() == kMaxOutputChannels - 1);
    LayoutProbe narrow;
    narrow.setChannelLayout(1, -3);
    CHECK(narrow.outputChannels() == 2 && narrow.firstChannel() == 0);
}

void testSaved() {
    Composition comp;
    comp.layers[2].audioOutput = 3;
    comp.layers[5].audioOutput = 9;
    const std::string text = compositionToJson(comp);
    CHECK(text.find("\"audioOutput\": \"out4\"") != std::string::npos);
    Composition back;
    std::string error;
    CHECK(compositionFromJson(text, back, error));
    CHECK(back.layers[2].audioOutput == 3);
    CHECK(back.layers[5].audioOutput == 0);
    CHECK(back.layers[0].audioOutput == 0);
    CHECK(compositionToJson(Composition{}).find("audioOutput") == std::string::npos);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_audio_routing_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    setDataDirectory(dir);
    Settings settings;
    settings.clipAudioChannel = 6;
    settings.clipAudioOutputs[1].device = "dante-1";
    settings.clipAudioOutputs[1].channel = 9;
    settings.clipAudioOutputs[1].levelDb = -4.5f;
    settings.clipAudioOutputs[1].mute = true;
    CHECK(saveSettings(settings));
    Settings loaded;
    CHECK(loadSettings(loaded));
    CHECK(loaded.clipAudioChannel == 5);
    CHECK(loaded.clipAudioOutputs[1].device == "dante-1" && loaded.clipAudioOutputs[1].channel == 9);
    CHECK(loaded.clipAudioOutputs[1].levelDb == -4.5f && loaded.clipAudioOutputs[1].mute);
    CHECK(loaded.clipAudioOutputs[0].isDefault() && loaded.clipAudioOutputs[3].isDefault());
    Settings plain;
    CHECK(saveSettings(plain));
    Settings plainBack;
    CHECK(loadSettings(plainBack) && plainBack.clipAudioChannel == 1 && plainBack.clipAudioOutputs[1].isDefault());
    std::filesystem::remove_all(dir, ec);
}

}

int main() {
    testChannels();
    testRequests();
    testMix();
    testExpand();
    testLayout();
    testSaved();
    return testing::finish();
}
