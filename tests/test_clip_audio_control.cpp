#include "check.hpp"

#include "audio/clip_audio_driver.hpp"
#include "audio/clip_audio_fx.hpp"
#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_source.hpp"
#include "audio/clip_audio_types.hpp"
#include "audio/clip_audio_voice.hpp"
#include "control/control_system.hpp"
#include "control/netsync_show.hpp"
#include "control/timeline_system.hpp"
#include "core/composition.hpp"
#include "core/edit_history.hpp"
#include "core/preset.hpp"
#include "core/show_timeline.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

thread_local bool gCounting = false;
thread_local unsigned long long gAllocations = 0;

}

void* operator new(std::size_t size) {
    if (gCounting) {
        ++gAllocations;
    }
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (memory == nullptr) {
        throw std::bad_alloc();
    }
    return memory;
}

void* operator new[](std::size_t size) {
    if (gCounting) {
        ++gAllocations;
    }
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (memory == nullptr) {
        throw std::bad_alloc();
    }
    return memory;
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    if (gCounting) {
        ++gAllocations;
    }
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    if (gCounting) {
        ++gAllocations;
    }
    return std::malloc(size == 0 ? 1 : size);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

using namespace nvj;

namespace {

constexpr double kPi = 3.14159265358979323846;

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<int>::is_always_lock_free);
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<double>::is_always_lock_free);

class FakeHost final : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return blackoutOn; }
    void setBlackout(bool on) override { blackoutOn = on; }
    bool blackoutOn = false;
};

bool near(float a, float b, float tolerance = 1.0e-4f) {
    return std::fabs(a - b) <= tolerance;
}

int index(const std::string& id) {
    return controlTargetIndex(id);
}

const std::array<const char*, kAudioFxParamCount> kSuffixes = {
    "bypass",
    "compressor/enable",
    "compressor/threshold",
    "compressor/ratio",
    "compressor/attack",
    "compressor/release",
    "compressor/knee",
    "compressor/makeup",
    "compressor/mix",
    "delay/enable",
    "delay/time",
    "delay/feedback",
    "delay/tone",
    "delay/ping-pong",
    "delay/mix",
    "reverb/enable",
    "reverb/size",
    "reverb/damping",
    "reverb/pre-delay",
    "reverb/mix",
};

const std::array<const char*, kAudioFxBuses> kPrefixes = {"sound/group/1/fx/", "sound/group/2/fx/", "sound/group/3/fx/", "sound/group/4/fx/", "sound/group/5/fx/", "sound/group/6/fx/", "sound/group/7/fx/", "sound/group/8/fx/", "sound/master/fx/", "sound/layer/1/fx/", "sound/layer/2/fx/", "sound/layer/3/fx/", "sound/layer/4/fx/", "sound/layer/5/fx/", "sound/layer/6/fx/", "sound/layer/7/fx/", "sound/layer/8/fx/", "sound/layer/9/fx/", "sound/layer/10/fx/", "sound/layer/11/fx/", "sound/layer/12/fx/", "sound/layer/13/fx/", "sound/layer/14/fx/", "sound/layer/15/fx/", "sound/layer/16/fx/"};

std::string idOf(int bus, int param) {
    return std::string(kPrefixes[static_cast<size_t>(bus)]) + kSuffixes[static_cast<size_t>(param)];
}

bool isSwitch(int param) {
    return audioFxParamInfo(static_cast<AudioFxParam>(param)).toggle;
}

void testTargets() {
    const auto& targets = controlTargets();
    std::set<std::string> seen;
    size_t fxCount = 0;
    for (const ControlTarget& target : targets) {
        CHECK(seen.insert(target.id).second);
        if (target.item == ControlItem::AudioFx) {
            ++fxCount;
        }
    }
    CHECK(fxCount == static_cast<size_t>(kAudioFxBuses * kAudioFxParamCount));
    CHECK(fxCount == 500);
    size_t continuous = 0;
    size_t switches = 0;
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        for (int param = 0; param < kAudioFxParamCount; ++param) {
            const std::string id = idOf(bus, param);
            CHECK(audioFxTargetId(bus, static_cast<AudioFxParam>(param)) == id);
            const int found = index(id);
            CHECK(found >= 0);
            if (found < 0) {
                continue;
            }
            const ControlTarget& target = targets[static_cast<size_t>(found)];
            CHECK(target.item == ControlItem::AudioFx);
            CHECK(target.index == bus && target.param == param);
            CHECK(target.kind == (isSwitch(param) ? ControlKind::Toggle : ControlKind::Continuous));
            continuous += target.kind == ControlKind::Continuous ? 1 : 0;
            switches += target.kind == ControlKind::Toggle ? 1 : 0;
        }
    }
    CHECK(continuous == 375 && switches == 125);
    CHECK(index("sound/group/9/fx/bypass") < 0);
    CHECK(index("sound/group/0/fx/bypass") < 0);
    CHECK(index("sound/master/fx/chorus/depth") < 0);
    CHECK(index("sound/layer/17/fx/bypass") < 0);
    CHECK(index("sound/layer/0/fx/bypass") < 0);
    CHECK(index("sound/master/fx/delay/enabled") < 0);

    const int firstFx = index("sound/group/1/fx/bypass");
    CHECK(firstFx == index("master/stop") + 1);
    CHECK(static_cast<size_t>(firstFx) + fxCount == static_cast<size_t>(index("selected/opacity")));
    CHECK(index("sound/layer/1/level") >= 0 && index("sound/layer/1/level") < firstFx);

    const netsync::ShowLayout& show = netsync::ShowLayout::get();
    size_t inShow = 0;
    for (size_t i = 0; i < targets.size(); ++i) {
        if (targets[i].item == ControlItem::AudioFx) {
            CHECK(show.indexOfTarget[i] == -1);
        } else if (show.indexOfTarget[i] >= 0) {
            ++inShow;
        }
    }
    CHECK(inShow == show.targets.size());
    for (const std::string& id : show.ids) {
        CHECK(id.find("/fx/") == std::string::npos || id.compare(0, 6, "sound/") != 0);
    }
    CHECK(show.layout.total() <= netsync::kMaxStateValues);
    std::printf("control targets: %zu in all, %zu for audio effects (%zu continuous, %zu switches), none in the netsync show state (%zu values of %zu)\n", targets.size(), fxCount, continuous, switches, show.layout.total(), netsync::kMaxStateValues);
}

void testUnitMapping() {
    for (int p = 0; p < kAudioFxParamCount; ++p) {
        const AudioFxParam param = static_cast<AudioFxParam>(p);
        const AudioFxParamInfo& info = audioFxParamInfo(param);
        if (info.toggle) {
            CHECK(audioFxParamFromUnit(param, 0.0f) == 0.0f);
            CHECK(audioFxParamFromUnit(param, 0.49f) == 0.0f);
            CHECK(audioFxParamFromUnit(param, 0.5f) == 1.0f);
            CHECK(audioFxParamFromUnit(param, 1.0f) == 1.0f);
            CHECK(audioFxParamToUnit(param, 0.0f) == 0.0f);
            CHECK(audioFxParamToUnit(param, 1.0f) == 1.0f);
            continue;
        }
        CHECK(audioFxParamFromUnit(param, 0.0f) == info.low);
        CHECK(audioFxParamFromUnit(param, 1.0f) == info.high);
        CHECK(audioFxParamFromUnit(param, -3.0f) == info.low);
        CHECK(audioFxParamFromUnit(param, 7.0f) == info.high);
        CHECK(audioFxParamFromUnit(param, std::nanf("")) == info.low);
        CHECK(audioFxParamToUnit(param, info.low) == 0.0f);
        CHECK(audioFxParamToUnit(param, info.high) == 1.0f);
        CHECK(audioFxParamToUnit(param, info.low - 100.0f) == 0.0f);
        CHECK(audioFxParamToUnit(param, info.high + 100.0f) == 1.0f);
        float previous = -1.0e9f;
        float worst = 0.0f;
        for (int step = 0; step <= 200; ++step) {
            const float unit = static_cast<float>(step) / 200.0f;
            const float value = audioFxParamFromUnit(param, unit);
            CHECK(value >= info.low && value <= info.high);
            CHECK(value >= previous);
            previous = value;
            worst = std::max(worst, std::fabs(audioFxParamToUnit(param, value) - unit));
        }
        CHECK(worst < 2.0e-5f);
        const float middle = audioFxParamFromUnit(param, 0.5f);
        if (info.logarithmic) {
            CHECK(near(middle, std::sqrt(info.low * info.high), info.high * 1.0e-5f));
        } else {
            CHECK(near(middle, 0.5f * (info.low + info.high), 1.0e-4f));
        }
        CHECK(audioFxParamToUnit(param, std::nanf("")) >= 0.0f);
    }
    CHECK(audioFxParamInfo(AudioFxParam::DelayTime).logarithmic);
    CHECK(audioFxParamInfo(AudioFxParam::CompressorRatio).logarithmic);
    CHECK(audioFxParamInfo(AudioFxParam::DelayTone).logarithmic);
    CHECK(!audioFxParamInfo(AudioFxParam::DelayMix).logarithmic);
    CHECK(!audioFxParamInfo(AudioFxParam::ReverbPreDelay).logarithmic);
    std::printf("unit mapping: delay time at 0.5 is %.1f ms, ratio %.2f : 1, tone %.0f Hz, threshold %.1f dB\n", static_cast<double>(audioFxParamFromUnit(AudioFxParam::DelayTime, 0.5f)), static_cast<double>(audioFxParamFromUnit(AudioFxParam::CompressorRatio, 0.5f)), static_cast<double>(audioFxParamFromUnit(AudioFxParam::DelayTone, 0.5f)), static_cast<double>(audioFxParamFromUnit(AudioFxParam::CompressorThreshold, 0.5f)));
}

void testRouter() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    FakeHost host;
    ControlRouter router(*comp, host);
    const AudioFxChainSettings defaults;
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        for (int p = 0; p < kAudioFxParamCount; ++p) {
            const AudioFxParam param = static_cast<AudioFxParam>(p);
            const int target = index(idOf(bus, p));
            CHECK(target >= 0);
            const float before = router.value(target);
            CHECK(near(before, audioFxParamToUnit(param, audioFxParamValue(defaults, param))));
            for (const float unit : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
                CHECK(router.set(target, unit, false));
                const float stored = audioFxParamValue(comp->audioMix.fx.bus(bus), param);
                CHECK(stored == audioFxParamFromUnit(param, isSwitch(p) ? (unit >= 0.5f ? 1.0f : 0.0f) : unit));
                const float expected = isSwitch(p) ? (unit >= 0.5f ? 1.0f : 0.0f) : unit;
                CHECK(near(router.value(target), expected, 2.0e-5f));
                if (isSwitch(p)) {
                    CHECK(router.state(target) == (unit >= 0.5f));
                    CHECK(router.lit(target) == (unit >= 0.5f));
                }
            }
            CHECK(router.set(target, 7.0f, false));
            CHECK(near(router.value(target), 1.0f));
            CHECK(!router.set(target, std::nanf(""), false));
            CHECK(!router.set(target, std::numeric_limits<float>::quiet_NaN(), false));
            comp->audioMix.fx.bus(bus) = AudioFxChainSettings{};
        }
    }
    CHECK(comp->audioMix.fx.isDefault());
    const int bypass = index("sound/group/2/fx/bypass");
    CHECK(router.toggle(bypass));
    CHECK(comp->audioMix.fx.groups[1].bypass);
    CHECK(!comp->audioMix.fx.groups[0].bypass && !comp->audioMix.fx.master.bypass);
    CHECK(router.toggle(bypass));
    CHECK(!comp->audioMix.fx.groups[1].bypass);
    CHECK(!router.toggle(index("sound/group/2/fx/delay/mix")));
    CHECK(router.set(index("sound/group/1/fx/delay/time"), 0.5f, false));
    CHECK(near(comp->audioMix.fx.groups[0].delay.timeMs, std::sqrt(kFxDelayMinMs * kFxDelayMaxMs), 0.05f));
    CHECK(comp->audioMix.fx.groups[1].delay.timeMs == DelaySettings{}.timeMs);
    const ClipAudioMix mix = sanitisedMix(comp->audioMix);
    CHECK(mix.fx == comp->audioMix.fx);
}

struct DataFolder {
    std::filesystem::path path;
    DataFolder() {
        path = std::filesystem::temp_directory_path() / ("nvj_audio_control_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
        const std::string text = path.string();
#ifdef _WIN32
        _putenv_s("NYREXVJ_DATA_DIR", text.c_str());
#else
        setenv("NYREXVJ_DATA_DIR", text.c_str(), 1);
#endif
    }
    ~DataFolder() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

void testSources() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    FakeHost host;
    ControlSystem system(*comp, host);
    system.configure(ControlConfig());

    OscMessage osc;
    osc.address = "/nyrex/sound/group/1/fx/delay/mix";
    osc.arguments.push_back(OscArgument::fromFloat(0.5f));
    CHECK(system.handleOsc(osc));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.5f));
    osc.address = "/nyrex/sound/master/fx/reverb/enable";
    osc.arguments.clear();
    CHECK(system.handleOsc(osc));
    CHECK(comp->audioMix.fx.master.reverb.enabled);
    CHECK(system.handleOsc(osc));
    CHECK(!comp->audioMix.fx.master.reverb.enabled);
    osc.address = "/nyrex/sound/master/fx/compressor/ratio";
    osc.arguments.push_back(OscArgument::fromFloat(1.0f));
    CHECK(system.handleOsc(osc));
    CHECK(comp->audioMix.fx.master.compressor.ratio == kFxRatioMax);
    osc.address = "/nyrex/sound/master/fx/compressor/nothing";
    CHECK(!system.handleOsc(osc));

    OscMessage relative;
    relative.address = "/nyrex/sound/group/1/fx/delay/mix";
    relative.arguments = {OscArgument::fromText("+"), OscArgument::fromFloat(0.25f)};
    CHECK(system.handleOsc(relative));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.75f));
    relative.arguments = {OscArgument::fromText("*"), OscArgument::fromFloat(0.5f)};
    CHECK(system.handleOsc(relative));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.375f));
    relative.arguments = {OscArgument::fromText("-"), OscArgument::fromFloat(2.0f)};
    CHECK(system.handleOsc(relative));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.0f));
    relative.arguments = {OscArgument::fromText("%"), OscArgument::fromFloat(2.0f)};
    CHECK(!system.handleOsc(relative));
    const unsigned long long before = system.oscQueries();
    relative.arguments = {OscArgument::fromText("?")};
    CHECK(system.handleOsc(relative));
    CHECK(system.oscQueries() == before + 1);
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.0f));

    system.startLearn(-1, "sound/group/2/fx/compressor/threshold");
    system.injectMidi({0xB0, 20, 100});
    system.update(0.016);
    CHECK(!system.learning());
    CHECK(system.bindings().size() == 1 && system.bindings()[0].target == "sound/group/2/fx/compressor/threshold");
    system.injectMidi({0xB0, 20, 127});
    system.update(0.016);
    CHECK(comp->audioMix.fx.groups[1].compressor.thresholdDb == kFxThresholdMaxDb);
    system.injectMidi({0xB0, 20, 0});
    system.update(0.016);
    CHECK(comp->audioMix.fx.groups[1].compressor.thresholdDb == kFxThresholdMinDb);
    system.startLearn(-1, "sound/master/fx/bypass");
    system.injectMidi({0x90, 36, 100});
    system.update(0.016);
    CHECK(!comp->audioMix.fx.master.bypass);
    system.injectMidi({0x90, 36, 100});
    system.update(0.016);
    CHECK(comp->audioMix.fx.master.bypass);
    system.injectMidi({0x80, 36, 0});
    system.update(0.016);
    CHECK(!comp->audioMix.fx.master.bypass);

    CHECK(system.setTarget(index("sound/group/1/fx/delay/feedback"), 1.0f));
    CHECK(comp->audioMix.fx.groups[0].delay.feedback == kFxFeedbackMax);
    CHECK(system.fireTarget("sound/group/1/fx/delay/ping-pong", 1.0f));
    CHECK(comp->audioMix.fx.groups[0].delay.pingPong);
    CHECK(!system.fireTarget("sound/group/1/fx/delay/unknown", 1.0f));

    comp->audioMix.fx.groups[0].delay.mix = 0.0f;
    ShowTimeline timeline;
    Lane lane;
    lane.target = "sound/group/1/fx/delay/mix";
    lane.keys.push_back(Keyframe{0.0, 0.0f, KeyShape::Linear});
    lane.keys.push_back(Keyframe{4.0, 1.0f, KeyShape::Linear});
    timeline.lanes.push_back(lane);
    Lane toggleLane;
    toggleLane.target = "sound/group/1/fx/bypass";
    toggleLane.keys.push_back(Keyframe{0.0, 0.0f, KeyShape::Linear});
    toggleLane.keys.push_back(Keyframe{3.0, 1.0f, KeyShape::Hold});
    timeline.lanes.push_back(toggleLane);
    TimelineRunner runner;
    TimelineConfig config;
    config.enabled = true;
    runner.configure(config);
    runner.play();
    ControlTimelineHost timelineHost(system);
    CHECK(timelineHost.laneKind("sound/group/1/fx/delay/mix") == LaneKind::Continuous);
    CHECK(timelineHost.laneKind("sound/group/1/fx/bypass") == LaneKind::Toggle);
    CHECK(timelineHost.laneKind("sound/group/1/fx/chorus") == LaneKind::Refused);
    TimelineInputs inputs;
    inputs.clock = 100.0;
    std::vector<Cue> cues;
    float seenMiddle = -1.0f;
    for (int step = 0; step < 300; ++step) {
        inputs.clock += 1.0 / 60.0;
        runner.update(inputs, timeline, cues, timelineHost);
        if (step == 119) {
            seenMiddle = comp->audioMix.fx.groups[0].delay.mix;
        }
    }
    CHECK(runner.laneStatus("sound/group/1/fx/delay/mix") == LaneStatus::Following);
    CHECK(seenMiddle > 0.35f && seenMiddle < 0.65f);
    CHECK(comp->audioMix.fx.groups[0].delay.mix > 0.99f);
    CHECK(comp->audioMix.fx.groups[0].bypass);
    std::printf("timeline lane on delay mix: %.3f after 2 s of 4 s, %.3f after 5 s; MIDI learn, OSC, API entry and timeline all moved the same fields\n", static_cast<double>(seenMiddle), static_cast<double>(comp->audioMix.fx.groups[0].delay.mix));
}

bool laneRefusedButKept() {
    ShowTimeline timeline;
    Lane lane;
    lane.target = "sound/group/1/fx/chorus/depth";
    lane.keys.push_back(Keyframe{0.0, 0.0f, KeyShape::Linear});
    lane.keys.push_back(Keyframe{2.0, 1.0f, KeyShape::Linear});
    timeline.lanes.push_back(lane);
    ShowTimeline loaded;
    if (!timelineFromJson(timelineToJson(timeline), loaded) || loaded.lanes.size() != 1) {
        return false;
    }
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    FakeHost host;
    ControlSystem system(*comp, host);
    ControlTimelineHost timelineHost(system);
    TimelineRunner runner;
    TimelineConfig config;
    config.enabled = true;
    runner.configure(config);
    runner.play();
    TimelineInputs inputs;
    inputs.clock = 10.0;
    std::vector<Cue> cues;
    for (int step = 0; step < 10; ++step) {
        inputs.clock += 0.1;
        runner.update(inputs, loaded, cues, timelineHost);
    }
    return runner.laneStatus("sound/group/1/fx/chorus/depth") == LaneStatus::Unavailable && loaded.lanes[0].target == "sound/group/1/fx/chorus/depth" && loaded.lanes[0].keys.size() == 2;
}

void testUndo() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    FakeHost host;
    ControlSystem system(*comp, host);
    EditHistory history;
    system.setHistory(&history);
    history.reset(*comp);
    const auto settle = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            history.observe(*comp, 0.1, false);
        }
    };
    CHECK(!history.canUndo());

    CHECK(system.fireTarget("sound/group/1/fx/delay/mix", 0.9f));
    settle(1);
    CHECK(history.undoCount() == 0);
    CHECK(history.canUndo());
    settle(5);
    CHECK(history.undoCount() == 1);
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.9f));
    CHECK(history.undo(*comp, 1000));
    CHECK(comp->audioMix.fx.groups[0].delay.mix == DelaySettings{}.mix);
    CHECK(!history.canUndo());
    CHECK(history.redo(*comp, 1000));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.9f));
    CHECK(history.undo(*comp, 1000));

    {
        const WriteScope scope(system, WriteSource::Timeline);
        for (int i = 0; i <= 20; ++i) {
            CHECK(system.fireTarget("sound/master/fx/reverb/mix", static_cast<float>(i) / 20.0f));
            CHECK(system.fireTarget("sound/master/fx/bypass", i % 2 == 0 ? 1.0f : 0.0f));
            history.observe(*comp, 0.016, false);
        }
    }
    settle(10);
    CHECK(near(comp->audioMix.fx.master.reverb.mix, 1.0f));
    CHECK(history.undoCount() == 0);
    CHECK(!history.canUndo());
    {
        const WriteScope scope(system, WriteSource::Script);
        CHECK(system.fireTarget("sound/group/2/fx/compressor/makeup", 1.0f));
    }
    settle(10);
    CHECK(history.undoCount() == 0);
    CHECK(!history.canUndo());

    CHECK(system.fireTarget("sound/master/fx/delay/time", 0.2f));
    {
        const WriteScope scope(system, WriteSource::Timeline);
        CHECK(system.fireTarget("sound/master/fx/reverb/mix", 0.3f));
        CHECK(system.fireTarget("sound/master/fx/bypass", 0.0f));
    }
    settle(10);
    CHECK(history.undoCount() == 1);
    const float handTime = comp->audioMix.fx.master.delay.timeMs;
    CHECK(near(comp->audioMix.fx.master.reverb.mix, 0.3f));
    {
        const WriteScope scope(system, WriteSource::Timeline);
        CHECK(system.fireTarget("sound/master/fx/reverb/mix", 0.6f));
    }
    CHECK(history.undo(*comp, 1000));
    CHECK(comp->audioMix.fx.master.delay.timeMs == DelaySettings{}.timeMs);
    CHECK(near(comp->audioMix.fx.master.reverb.mix, 0.6f));
    CHECK(history.redo(*comp, 1000));
    CHECK(comp->audioMix.fx.master.delay.timeMs == handTime);
    CHECK(near(comp->audioMix.fx.master.reverb.mix, 0.6f));

    comp->audioMix.fx.groups[1].compressor.enabled = true;
    comp->audioMix.fx.groups[1].compressor.thresholdDb = -33.0f;
    settle(10);
    CHECK(history.undoCount() == 2);
    CHECK(history.undo(*comp, 1000));
    CHECK(!comp->audioMix.fx.groups[1].compressor.enabled);
    CHECK(comp->audioMix.fx.groups[1].compressor.thresholdDb == CompressorSettings{}.thresholdDb);

    history.reset(*comp);
    comp->audioMix.master.gainDb = -9.0f;
    settle(10);
    CHECK(history.undoCount() == 0);

    history.reset(*comp);
    CHECK(system.fireTarget("sound/group/1/fx/delay/mix", 0.5f));
    history.observe(*comp, 0.0, true);
    history.observe(*comp, 1.0, true);
    CHECK(history.undoCount() == 0);
    history.observe(*comp, 1.0, false);
    CHECK(history.undoCount() == 1);
    {
        const WriteScope scope(system, WriteSource::Timeline);
        CHECK(system.fireTarget("sound/group/1/fx/delay/mix", 0.7f));
    }
    CHECK(!history.undo(*comp, 1000));
    CHECK(near(comp->audioMix.fx.groups[0].delay.mix, 0.7f));
    std::printf("undo: a hand change is one step per value, timeline and script writes are not steps (%zu steps left)\n", history.undoCount());
}

struct Rig {
    std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    FakeHost host;
    std::unique_ptr<ControlRouter> router;
    std::array<LayerAudioRequest, kClipAudioLayers> layers;
    double wall = 0.0;
    std::vector<float> out;

    explicit Rig(int group, float amplitude) {
        router = std::make_unique<ControlRouter>(*comp, host);
        driver->feeder().setSourceFactory([amplitude](const std::string&, std::string&) -> std::unique_ptr<AudioFileSource> {
            return std::make_unique<AudioFileSource>(std::make_unique<ToneReader>(48000, 440.0, 30.0, amplitude));
        });
        driver->setLatencySeconds(0.04);
        driver->startOutputManual(0.04);
        comp->audioMix.limiter = false;
        layers[0].wanted = true;
        layers[0].path = "tone";
        layers[0].rangeOut = 30.0;
        layers[0].group = group;
        layers[0].nominalSpeed = 1.0;
    }

    void frame() {
        wall += 1.0 / 60.0;
        layers[0].position = wall;
        driver->setMix(comp->audioMix);
        driver->update(wall, layers);
        driver->feeder().pump();
        std::vector<float> block(480 * 2);
        for (size_t at = 0; at < 800; at += 480) {
            const size_t n = std::min<size_t>(480, 800 - at);
            driver->mixer().render(block.data(), n);
            for (size_t i = 0; i < n; ++i) {
                out.push_back(block[2 * i]);
            }
        }
    }
};

double largestStep(const std::vector<float>& data, size_t from, size_t to) {
    double worst = 0.0;
    for (size_t i = std::max<size_t>(from, 1); i < to && i < data.size(); ++i) {
        worst = std::max(worst, static_cast<double>(std::fabs(data[i] - data[i - 1])));
    }
    return worst;
}

double peakOf(const std::vector<float>& data, size_t from, size_t to) {
    double peak = 0.0;
    for (size_t i = from; i < to && i < data.size(); ++i) {
        peak = std::max(peak, static_cast<double>(std::fabs(data[i])));
    }
    return peak;
}

void prepareChain(AudioFxChainSettings& chain, int param) {
    const AudioFxParam kind = static_cast<AudioFxParam>(param);
    switch (kind) {
    case AudioFxParam::Bypass:
        chain.compressor.enabled = true;
        chain.delay.enabled = true;
        chain.reverb.enabled = true;
        chain.delay.mix = 0.5f;
        chain.reverb.mix = 0.5f;
        break;
    case AudioFxParam::CompressorEnabled:
    case AudioFxParam::CompressorThreshold:
    case AudioFxParam::CompressorRatio:
    case AudioFxParam::CompressorAttack:
    case AudioFxParam::CompressorRelease:
    case AudioFxParam::CompressorKnee:
    case AudioFxParam::CompressorMakeup:
    case AudioFxParam::CompressorMix:
        chain.compressor.enabled = kind != AudioFxParam::CompressorEnabled;
        chain.compressor.thresholdDb = -40.0f;
        break;
    case AudioFxParam::DelayEnabled:
    case AudioFxParam::DelayTime:
    case AudioFxParam::DelayFeedback:
    case AudioFxParam::DelayTone:
    case AudioFxParam::DelayPingPong:
    case AudioFxParam::DelayMix:
        chain.delay.enabled = kind != AudioFxParam::DelayEnabled;
        chain.delay.mix = 0.5f;
        break;
    default:
        chain.reverb.enabled = kind != AudioFxParam::ReverbEnabled;
        chain.reverb.mix = 0.5f;
        break;
    }
}

struct JumpResult {
    double upRatio = 0.0;
    double downRatio = 0.0;
    double hardCutRatio = 0.0;
};

JumpResult runJump(int bus, int param, float low, float high) {
    const int group = bus >= kAudioFxMasterBus ? 0 : bus + 1;
    Rig rig(group, 0.05f);
    prepareChain(rig.comp->audioMix.fx.bus(bus), param);
    const int target = index(idOf(bus, param));
    rig.router->set(target, low, false);
    constexpr int kUp = 60;
    constexpr int kDown = 180;
    constexpr int kEnd = 300;
    for (int f = 0; f < kEnd; ++f) {
        if (f == kUp) {
            rig.router->set(target, high, false);
        } else if (f == kDown) {
            rig.router->set(target, low, false);
        }
        rig.frame();
    }
    const size_t up = static_cast<size_t>(kUp) * 800;
    const size_t down = static_cast<size_t>(kDown) * 800;
    const size_t end = static_cast<size_t>(kEnd) * 800;
    const double before = largestStep(rig.out, up - 4800, up);
    const double settledHigh = largestStep(rig.out, down - 4800, down);
    const double settledLow = largestStep(rig.out, end - 4800, end);
    double ramp = 0.0;
    if (static_cast<AudioFxParam>(param) == AudioFxParam::DelayTime) {
        Rig slow(group, 0.05f);
        prepareChain(slow.comp->audioMix.fx.bus(bus), param);
        slow.router->set(target, low, false);
        for (int f = 0; f < 60; ++f) {
            slow.frame();
        }
        for (int f = 0; f < 120; ++f) {
            slow.router->set(target, low + (high - low) * static_cast<float>(f) / 120.0f, false);
            slow.frame();
        }
        ramp = largestStep(slow.out, 60 * 800, 180 * 800);
    }
    JumpResult result;
    const double refUp = std::max({before, settledHigh, ramp, 1.0e-6});
    const double refDown = std::max({settledHigh, settledLow, ramp, 1.0e-6});
    result.upRatio = largestStep(rig.out, up, up + 9600) / refUp;
    result.downRatio = largestStep(rig.out, down, down + 9600) / refDown;
    result.hardCutRatio = std::max(peakOf(rig.out, up - 4800, up), peakOf(rig.out, down - 4800, down)) / std::max(refUp, refDown);
    return result;
}

void testClickFree() {
    double worst = 0.0;
    std::string worstWhere;
    double worstHardCut = 1.0e9;
    int runs = 0;
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        for (int param = 0; param < kAudioFxParamCount; ++param) {
            const AudioFxParam kind = static_cast<AudioFxParam>(param);
            float low = 0.0f;
            float high = 1.0f;
            if (kind == AudioFxParam::DelayTime) {
                low = 0.45f;
                high = 0.55f;
            }
            const JumpResult result = runJump(bus, param, low, high);
            ++runs;
            const double ratio = std::max(result.upRatio, result.downRatio);
            if (ratio > worst) {
                worst = ratio;
                worstWhere = idOf(bus, param);
            }
            worstHardCut = std::min(worstHardCut, result.hardCutRatio);
            if (ratio >= 2.0) {
                std::printf("click check failed for %s: up %.2f, down %.2f\n", idOf(bus, param).c_str(), result.upRatio, result.downRatio);
            }
            CHECK(ratio < 2.0);
        }
    }
    std::printf("click check through the control path: %d jumps (every value of the four layers, group 1, group 2 and the master, 0 to 1 and back, delay time 0.45 to 0.55 against the largest step of a slow ramp over the same span, because the repeat beats against the dry sound), the largest step after a jump is %.2f times the step of the steady 440 Hz sine (%s); a hard cut would be at least %.1f times\n", runs, worst, worstWhere.c_str(), worstHardCut);
    CHECK(worstHardCut > 4.0);
    const JumpResult wide = runJump(0, static_cast<int>(AudioFxParam::DelayTime), 0.70f, 0.80f);
    const double wideRatio = std::max(wide.upRatio, wide.downRatio);
    CHECK(wideRatio < 2.5);
    CHECK(wideRatio > 1.0);
    std::printf("delay time jump from %.0f ms to %.0f ms: the largest step is %.2f times the largest step of a slow ramp over the same span, because the repeats glide in pitch while the time moves (about 60 ms), which is a swoop and no cut\n", static_cast<double>(audioFxParamFromUnit(AudioFxParam::DelayTime, 0.70f)), static_cast<double>(audioFxParamFromUnit(AudioFxParam::DelayTime, 0.80f)), wideRatio);
}

void testDryWetAndBypassValues() {
    Rig plain(0, 0.3f);
    for (int f = 0; f < 90; ++f) {
        plain.frame();
    }
    Rig wet(0, 0.3f);
    wet.comp->audioMix.fx.master.delay.enabled = true;
    wet.router->set(index("sound/master/fx/delay/mix"), 0.0f, false);
    for (int f = 0; f < 90; ++f) {
        wet.frame();
    }
    size_t same = 0;
    for (size_t i = 24000; i < plain.out.size() && i < wet.out.size(); ++i) {
        same += plain.out[i] == wet.out[i] ? 1 : 0;
    }
    CHECK(same == plain.out.size() - 24000);
    Rig bypassed(0, 0.3f);
    bypassed.comp->audioMix.fx.master.delay.enabled = true;
    bypassed.comp->audioMix.fx.master.delay.mix = 1.0f;
    bypassed.router->set(index("sound/master/fx/bypass"), 1.0f, false);
    for (int f = 0; f < 90; ++f) {
        bypassed.frame();
    }
    size_t sameBypassed = 0;
    for (size_t i = 24000; i < plain.out.size() && i < bypassed.out.size(); ++i) {
        sameBypassed += plain.out[i] == bypassed.out[i] ? 1 : 0;
    }
    CHECK(sameBypassed == plain.out.size() - 24000);
    std::printf("Dry/Wet 0 and Bypass set through the controls: %zu of %zu samples are bit for bit the sound without effects\n", same, plain.out.size() - 24000);
}

size_t feedFrames(AudioVoice& voice, std::uint32_t generation, size_t from, size_t count, float (*sample)(size_t)) {
    size_t written = 0;
    while (written < count) {
        const size_t n = std::min<size_t>(kVoiceChunkFrames, count - written);
        VoiceChunk* chunk = voice.beginWrite();
        if (chunk == nullptr) {
            break;
        }
        chunk->generation = generation;
        chunk->frames = static_cast<std::uint32_t>(n);
        chunk->end = false;
        chunk->startTimeline = static_cast<double>(from + written) / 48000.0;
        for (size_t i = 0; i < n; ++i) {
            const float v = sample(from + written + i);
            chunk->data[2 * i] = v;
            chunk->data[2 * i + 1] = v;
        }
        voice.commitWrite();
        written += n;
    }
    return written;
}

float constantSample(size_t) {
    return 0.2f;
}

float sineSample(size_t i) {
    return 0.2f * static_cast<float>(std::sin(2.0 * kPi * 330.0 * static_cast<double>(i) / 48000.0));
}

MixerControl delayControl(float mix) {
    MixerControl control;
    control.voices[0].active = true;
    control.voices[0].rate = 1.0;
    control.mix.limiter = false;
    control.mix.fx.master.delay.enabled = true;
    control.mix.fx.master.delay.timeMs = 1.0f;
    control.mix.fx.master.delay.feedback = 0.0f;
    control.mix.fx.master.delay.mix = mix;
    return control;
}

std::vector<float> renderBlocks(ClipAudioMixer& mixer, size_t frames, size_t block) {
    std::vector<float> out(frames * 2);
    for (size_t at = 0; at < frames; at += block) {
        mixer.render(out.data() + at * 2, std::min(block, frames - at));
    }
    return out;
}

size_t firstChange(const std::vector<float>& a, const std::vector<float>& b) {
    for (size_t i = 0; i < a.size() / 2 && i < b.size() / 2; ++i) {
        if (a[2 * i] != b[2 * i] || a[2 * i + 1] != b[2 * i + 1]) {
            return i;
        }
    }
    return std::min(a.size(), b.size()) / 2;
}

void testControlPathReachesTheNextBlock() {
    for (const size_t block : {64u, 480u, 1024u}) {
        std::unique_ptr<ClipAudioMixer> reference = std::make_unique<ClipAudioMixer>();
        feedFrames(reference->voice(0), 1, 0, 30000, constantSample);
        reference->voice(0).setGeneration(1);
        reference->publish(delayControl(0.0f));
        const std::vector<float> still = renderBlocks(*reference, 8192, block);

        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedFrames(mixer->voice(0), 1, 0, 30000, constantSample);
        mixer->voice(0).setGeneration(1);
        mixer->publish(delayControl(0.0f));
        std::vector<float> out(8192 * 2);
        const size_t publishBefore = (3000 / block + 1) * block;
        size_t at = 0;
        for (; at < 8192; at += block) {
            if (at == publishBefore) {
                mixer->publish(delayControl(1.0f));
            }
            mixer->render(out.data() + at * 2, std::min(block, 8192 - at));
        }
        const size_t first = firstChange(out, still);
        std::printf("a change published between two blocks reaches the output at the first sample of the next block: sample %zu with blocks of %zu\n", first, block);
        CHECK(first == publishBefore);
    }
}

void testSampleBoundary() {
    std::unique_ptr<ClipAudioDriver> plain = std::make_unique<ClipAudioDriver>();
    feedFrames(plain->mixer().voice(0), 1, 0, 30000, constantSample);
    plain->mixer().voice(0).setGeneration(1);
    plain->mixer().publish(delayControl(0.0f));
    const std::vector<float> reference = renderBlocks(plain->mixer(), 12000, 480);

    const auto build = []() {
        std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
        feedFrames(driver->mixer().voice(0), 1, 0, 30000, constantSample);
        driver->mixer().voice(0).setGeneration(1);
        driver->mixer().publish(delayControl(0.0f));
        return driver;
    };

    for (const size_t sample : {1u, 999u, 1000u, 1001u, 2047u, 2048u, 2049u, 4999u}) {
        for (const size_t block : {1u, 7u, 64u, 480u, 777u, 2048u, 6000u}) {
            std::unique_ptr<ClipAudioDriver> driver = build();
            CHECK(driver->scheduleFx(kAudioFxMasterBus, AudioFxParam::DelayMix, 1.0f, sample));
            const std::vector<float> out = renderBlocks(driver->mixer(), 6000, block);
            CHECK(firstChange(out, reference) == sample);
            const MixerStats stats = driver->mixerStats();
            CHECK(stats.fxEventsApplied == 1 && stats.fxEventsLate == 0 && stats.fxEventsDropped == 0);
        }
    }
    {
        std::unique_ptr<ClipAudioDriver> driver = build();
        CHECK(driver->audioClockFrames() == 0);
        CHECK(driver->scheduleFxAfter(kAudioFxMasterBus, AudioFxParam::DelayMix, 1.0f, 0.1));
        const std::vector<float> out = renderBlocks(driver->mixer(), 9600, 480);
        CHECK(firstChange(out, reference) == 4800);
    }
    {
        std::unique_ptr<ClipAudioDriver> later = build();
        renderBlocks(later->mixer(), 2000, 480);
        CHECK(later->audioClockFrames() == 2000);
        CHECK(later->scheduleFxAfter(kAudioFxMasterBus, AudioFxParam::DelayMix, 1.0f, 0.05));
        const std::vector<float> second = renderBlocks(later->mixer(), 6000, 480);
        std::unique_ptr<ClipAudioDriver> control = build();
        renderBlocks(control->mixer(), 2000, 480);
        const std::vector<float> same = renderBlocks(control->mixer(), 6000, 480);
        CHECK(firstChange(second, same) == 2400);
        CHECK(!later->scheduleFx(kAudioFxBuses, AudioFxParam::DelayMix, 1.0f, 10));
        CHECK(!later->scheduleFx(-1, AudioFxParam::DelayMix, 1.0f, 10));
        CHECK(!later->scheduleFx(0, AudioFxParam::Count, 1.0f, 10));
        CHECK(!later->scheduleFx(0, AudioFxParam::DelayMix, std::nanf(""), 10));
        CHECK(later->scheduleFxAfter(0, AudioFxParam::Bypass, 1.0f, -5.0));
    }
    {
        std::unique_ptr<ClipAudioDriver> driver = build();
        CHECK(driver->scheduleFx(0, AudioFxParam::DelayEnabled, 1.0f, 100));
        CHECK(driver->scheduleFx(0, AudioFxParam::DelayTime, 1.0f, 100));
        CHECK(driver->scheduleFx(0, AudioFxParam::DelayTime, 0.0f, 50));
        renderBlocks(driver->mixer(), 480, 480);
        CHECK(driver->mixerStats().fxEventsApplied == 3);
    }
    std::printf("events for sample N through the driver (unit values like the control targets): the first changed sample is N for N in 1, 999, 1000, 1001, 2047, 2048, 2049, 4999 and blocks of 1, 7, 64, 480, 777, 2048, 6000; 0.1 s at clock 0 is frame 4800, 0.05 s at clock 2000 is frame 4400\n");
}

void testNoAllocationInTheAudioCall() {
    std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
    AudioVoice& voice = mixer->voice(0);
    voice.setGeneration(1);
    MixerControl control;
    control.voices[0].active = true;
    control.voices[0].group = 1;
    control.voices[0].rate = 1.0;
    for (AudioFxChainSettings* chain : {&control.mix.fx.groups[0], &control.mix.fx.master}) {
        chain->compressor.enabled = true;
        chain->delay.enabled = true;
        chain->reverb.enabled = true;
    }
    mixer->publish(control);

    std::atomic<bool> stop{false};
    std::atomic<unsigned long long> pushed{0};
    std::atomic<unsigned long long> refused{0};
    std::thread producer([&] {
        unsigned seed = 12345u;
        const auto next = [&seed]() {
            seed = seed * 1664525u + 1013904223u;
            return seed >> 8;
        };
        while (!stop.load(std::memory_order_relaxed)) {
            const std::uint64_t clock = mixer->audioClockFrames();
            AudioFxEvent event;
            const int bus = static_cast<int>(next() % kAudioFxBuses);
            const AudioFxParam param = static_cast<AudioFxParam>(next() % kAudioFxParamCount);
            const float unit = static_cast<float>(next() % 1001u) / 1000.0f;
            if (audioFxEventFromUnit(bus, param, unit, clock + next() % 900u, event)) {
                if (mixer->scheduleFx(event)) {
                    pushed.fetch_add(1, std::memory_order_relaxed);
                } else {
                    refused.fetch_add(1, std::memory_order_relaxed);
                }
            }
            MixerControl published = control;
            published.mix.fx.master.delay.mix = static_cast<float>(next() % 101u) / 100.0f;
            mixer->publish(published);
            const auto wakeAt = std::chrono::steady_clock::now() + std::chrono::microseconds(150);
            while (std::chrono::steady_clock::now() < wakeAt) {
                std::this_thread::yield();
            }
        }
    });

    std::vector<float> out(480 * 2);
    unsigned long long allocations = 0;
    unsigned long long blocks = 0;
    bool finite = true;
    size_t fed = 0;
    for (int i = 0; i < 4000; ++i) {
        if (voice.chunksQueued() < 16) {
            fed += feedFrames(voice, 1, fed, 20 * kVoiceChunkFrames, sineSample);
        }
        gAllocations = 0;
        gCounting = true;
        mixer->render(out.data(), 480);
        gCounting = false;
        allocations += gAllocations;
        ++blocks;
        for (const float v : out) {
            finite = finite && std::isfinite(v);
        }
    }
    stop.store(true);
    producer.join();
    for (int i = 0; i < 8; ++i) {
        mixer->render(out.data(), 480);
    }
    const MixerStats stats = mixer->stats();
    CHECK(allocations == 0);
    CHECK(finite);
    CHECK(blocks == 4000);
    CHECK(pushed.load() > 100);
    CHECK(stats.fxEventsApplied <= pushed.load());
    CHECK(stats.fxEventsApplied + kFxPendingEvents >= pushed.load());
    CHECK(stats.fxEventsDropped == refused.load());
    std::printf("audio call with a producer thread: %llu blocks of 480 frames, %llu allocations inside render, %llu events pushed, %llu applied, %llu late, %llu refused; the atomics of the ring and the clock are lock free (static_assert)\n", blocks, allocations, pushed.load(), stats.fxEventsApplied, stats.fxEventsLate, refused.load());

    gAllocations = 0;
    gCounting = true;
    std::vector<int> probe(64);
    gCounting = false;
    CHECK(gAllocations >= 1);
    CHECK(probe.size() == 64);
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

std::filesystem::path compatFile(const char* name) {
    return std::filesystem::path(NYREXVJ_TEST_DATA) / "compat" / name;
}

void testVersions() {
    const std::string frozen = readFile(compatFile("composition_audio_fx_v1.json"));
    CHECK(!frozen.empty());
    std::unique_ptr<Composition> loaded = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(frozen, *loaded, error, &warnings));
    CHECK(warnings.empty());
    CHECK(!loaded->audioMix.fx.isDefault());
    const AudioFxSettings before = loaded->audioMix.fx;
    CHECK(compositionToJson(*loaded) == compositionToJson(*loaded));

    FakeHost host;
    ControlRouter router(*loaded, host);
    CHECK(router.set(index("sound/master/fx/delay/mix"), 0.77f, false));
    CHECK(router.set(index("sound/group/2/fx/reverb/size"), 0.25f, false));
    CHECK(router.set(index("sound/group/1/fx/compressor/ratio"), 0.5f, false));
    CHECK(router.set(index("sound/master/fx/bypass"), 1.0f, false));
    const std::string saved = compositionToJson(*loaded);
    std::unique_ptr<Composition> again = std::make_unique<Composition>();
    warnings.clear();
    CHECK(compositionFromJson(saved, *again, error, &warnings));
    CHECK(warnings.empty());
    CHECK(again->audioMix.fx == loaded->audioMix.fx);
    CHECK(again->audioMix.fx != before);
    const nlohmann::json doc = nlohmann::json::parse(saved);
    CHECK(doc["audio"]["fx"]["version"] == kAudioFxVersion);
    CHECK(kAudioFxVersion == 1);

    std::unique_ptr<Composition> untouched = std::make_unique<Composition>();
    CHECK(compositionFromJson(frozen, *untouched, error, &warnings));
    const std::string rewritten = compositionToJson(*untouched);
    std::string frozenLf = frozen;
    frozenLf.erase(std::remove(frozenLf.begin(), frozenLf.end(), '\r'), frozenLf.end());
    std::string rewrittenLf = rewritten;
    CHECK(rewrittenLf == frozenLf || rewrittenLf + "\n" == frozenLf || rewrittenLf == frozenLf + "\n");

    const std::string older = readFile(compatFile("composition_v0.108.0.json"));
    CHECK(!older.empty());
    std::unique_ptr<Composition> fromOlder = std::make_unique<Composition>();
    warnings.clear();
    CHECK(compositionFromJson(older, *fromOlder, error, &warnings));
    CHECK(warnings.empty());
    FakeHost olderHost;
    ControlRouter olderRouter(*fromOlder, olderHost);
    const AudioFxSettings olderFx = fromOlder->audioMix.fx;
    CHECK(olderRouter.set(index("sound/master/fx/reverb/mix"), 0.1f, false));
    CHECK(olderRouter.set(index("sound/master/fx/reverb/mix"), audioFxParamToUnit(AudioFxParam::ReverbMix, audioFxParamValue(olderFx.master, AudioFxParam::ReverbMix)), false));
    CHECK(fromOlder->audioMix.fx == olderFx);

    const std::string newer = readFile(compatFile("composition_audio_fx_newer.json"));
    CHECK(!newer.empty());
    {
        std::error_code ec;
        std::filesystem::create_directories(presetsDirectory(), ec);
        std::ofstream file(std::filesystem::path(presetsDirectory()) / "newer fx.json", std::ios::binary);
        CHECK(static_cast<bool>(file));
        file << newer;
    }
    std::unique_ptr<Composition> fromNewer = std::make_unique<Composition>();
    std::vector<std::string> presetWarnings;
    CHECK(loadUserPreset("newer fx", *fromNewer, error, &presetWarnings));
    CHECK(fromNewer->audioMix.fx.isDefault());
    CHECK(fromNewer->audioMix.master.gainDb == -2.0f);
    bool mentionsVersion = false;
    for (const std::string& warning : presetWarnings) {
        mentionsVersion = mentionsVersion || (warning.find("version 99") != std::string::npos && warning.find("not loaded") != std::string::npos);
    }
    CHECK(presetWarnings.size() == 1);
    CHECK(mentionsVersion);
    std::unique_ptr<Composition> silent = std::make_unique<Composition>();
    CHECK(loadUserPreset("newer fx", *silent, error));
    CHECK(silent->audioMix.fx.isDefault());

    CHECK(laneRefusedButKept());
    std::vector<MidiBinding> bindings;
    const std::string future = R"({"version":1,"bindings":[{"type":"cc","channel":1,"number":7,"target":"sound/group/1/fx/chorus/depth"},{"type":"cc","channel":1,"number":8,"target":"sound/group/1/fx/delay/mix"}]})";
    CHECK(bindingsFromJson(future, bindings));
    CHECK(bindings.size() == 1 && bindings[0].target == "sound/group/1/fx/delay/mix");
    std::printf("project versions: a project with audio.fx version 1 loads with no warning and saves the same text, a value set through a control is saved and loads back, version 99 loads with the effects off and the warning \"%s\", an id this program does not know is dropped from a mapping (%zu of 2 kept) and kept as an unavailable lane on a timeline\n", presetWarnings.empty() ? "" : presetWarnings[0].c_str(), bindings.size());
}

}

int main() {
    testTargets();
    testUnitMapping();
    testRouter();
    DataFolder folder;
    testSources();
    testUndo();
    testClickFree();
    testDryWetAndBypassValues();
    testControlPathReachesTheNextBlock();
    testSampleBoundary();
    testNoAllocationInTheAudioCall();
    testVersions();
    return testing::finish();
}
