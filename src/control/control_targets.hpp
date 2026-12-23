#pragma once

#include <array>

#include "core/composition.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

enum class ControlKind { Continuous, Toggle, Trigger };

enum class ControlItem {
    Level,
    Blackout,
    Bpm,
    Tap,
    Resync,
    Hue,
    Saturation,
    Brightness,
    Contrast,
    Opacity,
    Speed,
    Scale,
    Bypass,
    Solo,
    ClearLayer,
    ClipTrigger,
    ColumnTrigger,
    DeckSelect,
    DeckNext,
    DeckPrevious,
    EffectEnable,
    EffectOpacity,
    EffectParam,
    Macro,
    FeedbackFreeze,
    FeedbackReset,
    CameraOrbit,
    CameraTilt,
    CameraFov,
    WorldX,
    WorldY,
    WorldZ,
    WorldYaw,
    Crossfader,
    CrossfaderToA,
    CrossfaderToB,
    SoundLevel,
    SoundMute,
    SoundSolo,
    LayerMix,
    MasterMix,
    BusA,
    BusB,
    PreviousClip,
    NextClip,
    AutopilotNext,
    AutopilotPrevious,
    AutopilotRandom,
    LayerTransitionTime,
    StopAll,
    AudioFx,
    CuePoint,
    ClipSelect,
    ColumnSelect,
    BlendSelect,
    BlendNext,
    BlendPrevious,
    BlendRandom,
    LoopSelect,
    LoopNext,
    Reverse,
    ClipOpacity,
    ClipSpeed,
    ColumnStop,
    ColumnNext,
    ColumnPrevious,
    RandomJump,
    Continue,
    ControlPage,
    GlassRefraction,
    GlassDispersion,
    GroupOpacity,
    GroupBypass,
    GroupSolo,
    GroupEject,
    Playing,
    TempoHalve,
    TempoDouble,
    TempoNudgeDown,
    TempoNudgeUp,
    CrossfaderToCenter,
    ColumnRandom,
    RecordStart,
    RecordStop,
    RecordToggle,
    StreamStart,
    StreamStop,
    StreamToggle,
    OutputFreeze,
    TimelinePlay,
    TimelineStop,
    TimelineNextCue,
    TimelinePreviousCue,
    TimelinePosition,
    LightMaster,
    LightBlackout,
    SceneLook,
    LayerTransform,
    ClipTransform,
    GroupTransform,
    MasterTransform,
    SourceValue,
    LookRecall,
    LookNext,
    LookPrevious,
    LookBlend,
    SliceEnable,
    VenueRecall,
    EmergencyPicture,
    DjNext,
    DjPrevious,
    DeckPrepare,
    DeckTake
};

constexpr int kVenueTargets = 16;

constexpr int kSelectedLayerTarget = -2;
constexpr int kControlPages = 8;
constexpr int kSelectedColumnTarget = -2;
constexpr double kControlHoldSeconds = 1.0;
constexpr int kPlayingColumnTarget = -1;

constexpr int kSoundStrips = kClipAudioLayers + kClipAudioGroups + 1;
constexpr int kSoundMasterStrip = kSoundStrips - 1;

std::string audioFxTargetId(int bus, AudioFxParam param);

struct ControlTarget {
    std::string id;
    ControlKind kind = ControlKind::Continuous;
    ControlItem item = ControlItem::Level;
    int layer = -1;
    int index = 0;
    int slot = 0;
    int param = 0;
};

inline bool transformTarget(const ControlTarget& target) {
    return target.item >= ControlItem::LayerTransform && target.item <= ControlItem::MasterTransform;
}

inline bool sourceTarget(const ControlTarget& target) {
    return target.item == ControlItem::SourceValue;
}

inline bool deepEffectTarget(const ControlTarget& target) {
    if (target.item == ControlItem::ClipSelect || target.item == ControlItem::ColumnSelect || transformTarget(target) || sourceTarget(target)) {
        return true;
    }
    if (target.item >= ControlItem::BlendSelect && target.item <= ControlItem::ClipSpeed) {
        return true;
    }
    const bool effectItem = target.item == ControlItem::EffectEnable || target.item == ControlItem::EffectOpacity || target.item == ControlItem::EffectParam;
    return effectItem && (target.slot >= kEffectSlots || (target.item == ControlItem::EffectParam && target.param >= kBaseParamCount));
}

inline bool sharedControl(const ControlTarget& target) {
    return target.item < ControlItem::GroupOpacity;
}

inline bool controlNeedsHold(const ControlTarget& target) {
    return target.item == ControlItem::RecordStop || target.item == ControlItem::RecordToggle || target.item == ControlItem::StreamStop || target.item == ControlItem::StreamToggle;
}

inline bool controlFollowsKey(const ControlTarget& target) {
    return controlNeedsHold(target) || target.item == ControlItem::TempoNudgeDown || target.item == ControlItem::TempoNudgeUp;
}

const std::vector<ControlTarget>& controlTargets();
int controlTargetIndex(const std::string& id);
bool textControlValue(const ControlTarget& target, const std::string& text, float& value);

class ControlHost {
public:
    virtual ~ControlHost() = default;
    virtual void triggerClip(int layer, int column) = 0;
    virtual void releaseClip(int, int) {}
    virtual void triggerColumn(int column) = 0;
    virtual void clearLayer(int layer) = 0;
    virtual void stepClip(int, int) {}
    virtual void switchDeck(int index) = 0;
    virtual void tap() = 0;
    virtual void resync() = 0;
    virtual bool blackout() const = 0;
    virtual void setBlackout(bool on) = 0;
    virtual bool feedbackFrozen() const { return false; }
    virtual void setFeedbackFrozen(bool) {}
    virtual void resetFeedback() {}
    virtual void setExactLaunch(bool) {}
    virtual int selectedLayer() const { return 0; }
    virtual int selectedColumn() const { return 0; }
    virtual void jumpToCue(int, int) {}
    virtual void jumpRandom(int, bool) {}
    virtual void continueLayer(int) {}
    virtual int controlPage(bool) const { return 0; }
    virtual void changeControlPage(bool, int) {}
    virtual bool clipWaiting(int, int) const { return false; }
    virtual float liveValue(ControlItem, int) const { return 0.0f; }
    virtual void setLive(ControlItem, int, float) {}
};

enum class WriteSource { Hand, Timeline, Script };

class ControlObserver {
public:
    virtual ~ControlObserver() = default;
    virtual void controlWritten(int target, float value) = 0;
};

class ControlRouter {
public:
    ControlRouter(Composition& comp, ControlHost& host);

    void setObserver(ControlObserver* observer) { observer_ = observer; }

    bool set(int target, float value, bool edgeOnly, bool immediate = false);
    void advance(double dt);
    bool waiting(int target) const;
    bool toggle(int target);
    bool state(int target) const;
    bool lit(int target) const;
    bool loaded(int target) const;
    float value(int target) const;
    bool centred(int target) const;
    int subject(int target) const;
    int page(bool keys) const { return host_.controlPage(keys); }

private:
    ControlTarget resolve(const ControlTarget& target) const;
    void setContinuous(const ControlTarget& target, float value);
    void setToggle(const ControlTarget& target, bool on);
    void fire(const ControlTarget& target);
    bool pressHeld(int index, const ControlTarget& target, bool down);
    int randomColumn();
    ColorGrade& gradeFor(const ControlTarget& target);
    EffectSlot& slotFor(const ControlTarget& target);
    AudioStrip& stripFor(const ControlTarget& target);
    const AudioStrip& stripFor(const ControlTarget& target) const;
    AudioFxChainSettings& fxChainFor(const ControlTarget& target);
    const AudioFxChainSettings& fxChainFor(const ControlTarget& target) const;
    const EffectSlot& slotFor(const ControlTarget& target) const;
    Transform* transformFor(const ControlTarget& target);
    const Transform* transformFor(const ControlTarget& target) const;

    Composition& comp_;
    ControlHost& host_;
    struct Hold {
        double seconds = 0.0;
        bool fired = false;
    };
    std::unordered_map<int, float> previous_;
    std::unordered_map<int, Hold> holds_;
    std::array<int, kLayerCount> selectMemory_ = [] {
        std::array<int, kLayerCount> memory{};
        memory.fill(-1);
        return memory;
    }();
    int columnMemory_ = -1;
    int lastColumn_ = -1;
    int currentColumn() const;
    std::uint32_t listSeed_ = 0x9E3779B9u;
    ControlObserver* observer_ = nullptr;
};

}
