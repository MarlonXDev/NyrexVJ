#pragma once

#include "core/param_animation.hpp"
#include "core/clip_transport.hpp"
#include "core/knob.hpp"
#include "core/lineup.hpp"
#include "audio/clip_audio_types.hpp"
#include "core/column_pilot.hpp"
#include "core/look_list.hpp"
#include "core/playhead.hpp"
#include "core/transform.hpp"
#include "core/heap_array.hpp"
#include "core/sparse_array.hpp"
#include "core/transition_names.hpp"
#include "core/utf.hpp"
#include "scene3d/scene_look.hpp"
#include "scene3d/scene_world.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

constexpr int kLayerCount = 16;
constexpr int kDefaultLayerCount = 4;
constexpr int kColumnCount = 32;
static_assert(kPilotColumns == kColumnCount);
constexpr int kDefaultColumnCount = 8;
constexpr int kEffectSlots = 4;
constexpr float kLayerGlassMax = 2.0f;
constexpr int kMaxEffectSlots = 32;
constexpr size_t kMaxRackName = 40;
constexpr int kParamCount = 16;
constexpr int kBaseParamCount = 4;
constexpr int kGroupCount = 8;

enum class MixBus { Neutral = 0, A, B };
constexpr int kMixBusCount = 3;

enum class CrossfaderCurve { Linear = 0, ConstantPower, BothInMiddle, Cut };
constexpr int kCrossfaderCurveCount = 4;
enum class CrossfaderBehavior { Jump = 0, JumpReturn, Fade, JumpBack };
constexpr int kCrossfaderBehaviorCount = 4;
constexpr int kCellColorCount = 17;
constexpr std::uint32_t kCustomColorFlag = 0x1000000u;

inline std::uint32_t packCustomColor(int r, int g, int b) {
    return kCustomColorFlag | (static_cast<std::uint32_t>(r & 255) << 16) | (static_cast<std::uint32_t>(g & 255) << 8) | static_cast<std::uint32_t>(b & 255);
}

inline bool customColorSet(std::uint32_t value) {
    return (value & kCustomColorFlag) != 0;
}

std::string customColorHex(std::uint32_t value);
std::uint32_t customColorFromHex(const std::string& text);
enum LayerMaskMode { MaskOff = 0, MaskAllBelow, MaskOneBelow, LayerMaskModeCount };
constexpr size_t kMaxEffectResource = 260;
constexpr size_t kMaxEffectLabel = 48;
constexpr size_t kMaxLayerName = 40;
constexpr float kMinClipSpeed = 0.0f;
constexpr float kMaxClipSpeed = 4.0f;
constexpr size_t kMaxNotesBytes = 64 * 1024;

enum BlendMode {
    BlendNormal = 0,
    BlendAdd,
    BlendScreen,
    BlendMultiply,
    BlendSubtract,
    BlendDifference,
    BlendExclusion,
    BlendOverlay,
    BlendSoftLight,
    BlendHardLight,
    BlendLighten,
    BlendDarken,
    BlendColorDodge,
    BlendLinearBurn,
    BlendColorBurn,
    BlendDifferenceI,
    BlendCut,
    BlendLumaKey,
    BlendLumaKeyI,
    BlendLumaIsAlpha,
    BlendDisplace,
    BlendMask50,
    BlendRgb,
    BlendVideoBumper,
    BlendModeCount
};

constexpr int kEffectBlendModeCount = BlendDifferenceI + 1;

enum AudioBand {
    BandOff = 0,
    BandBass,
    BandMid,
    BandHigh,
    BandLevel,
    BandKick,
    BandLfo1,
    BandLfo2,
    BandLfo3,
    BandLfo4,
    BandMacro1,
    BandMacro2,
    BandMacro3,
    BandMacro4,
    BandMacro5,
    BandMacro6,
    BandMacro7,
    BandMacro8,
    BandBeat,
    BandBar,
    BandTimecodeSecond,
    BandTimecodeMinute,
    BandPlugin1,
    BandPlugin2,
    BandPlugin3,
    BandPlugin4,
    BandPlugin5,
    BandPlugin6,
    BandPlugin7,
    BandPlugin8,
    BandPersonPresent,
    BandPersonX,
    BandPersonY,
    BandPersonSize,
    BandPersonMotion,
    BandPersonCount,
    BandAudio1Bass,
    BandAudio1Kick = BandAudio1Bass + 4,
    BandAudio2Bass,
    BandAudio2Kick = BandAudio2Bass + 4,
    BandAudio3Bass,
    BandAudio3Kick = BandAudio3Bass + 4,
    BandAudio4Bass,
    BandAudio4Kick = BandAudio4Bass + 4,
    BandMixxxCrossfader,
    BandMixxxPlaying,
    BandMixxxCue,
    BandGroupSound1,
    BandGroupSound8 = BandGroupSound1 + 7,
    BandPitch,
    BandNote,
    BandAudio5Bass,
    BandAudio5Kick = BandAudio5Bass + 4,
    BandAudio6Bass,
    BandAudio6Kick = BandAudio6Bass + 4,
    BandAudio7Bass,
    BandAudio7Kick = BandAudio7Bass + 4,
    BandAudio8Bass,
    BandAudio8Kick = BandAudio8Bass + 4,
    BandBodyTopX,
    BandBodyTopY,
    BandBodyLeftX,
    BandBodyLeftY,
    BandBodyRightX,
    BandBodyRightY,
    BandCrossfader,
    BandRemote1,
    BandRemote8 = BandRemote1 + 7,
    BandSnare,
    BandHat,
    BandBuildUp,
    BandBreakdown,
    BandDrop,
    AudioBandCount
};

inline int audioInputBandOffset(int band) {
    if (band >= BandAudio1Bass && band <= BandAudio4Kick) {
        return band - BandAudio1Bass;
    }
    if (band >= BandAudio5Bass && band <= BandAudio8Kick) {
        return (BandAudio4Kick + 1 - BandAudio1Bass) + band - BandAudio5Bass;
    }
    return -1;
}

inline bool isAudioInputBandStart(int band) {
    const int offset = audioInputBandOffset(band);
    return offset >= 0 && offset % 5 == 0;
}

constexpr int kPluginBandCount = 8;

constexpr int kLfoCount = 4;
constexpr int kMacroCount = kKnobCount;
constexpr int kShaderMacroCount = 64;
constexpr int kNodeInputCount = kShaderMacroCount + 128 + 16;
constexpr int kLfoRateCount = 8;
constexpr float kLfoRateBeats[kLfoRateCount] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f};
constexpr int kMinBeatsPerBar = 2;
constexpr int kMaxBeatsPerBar = 8;

enum LfoShape {
    LfoSine = 0,
    LfoTriangle,
    LfoSaw,
    LfoSquare,
    LfoRandom,
    LfoSmooth,
    LfoRampDown,
    LfoPulse,
    LfoBounce,
    LfoExpRise,
    LfoEaseInOut,
    LfoSteps,
    LfoShapeCount
};

constexpr int kMaxLfoSteps = 16;

enum ModTarget {
    TargetOpacity = 0,
    TargetScale,
    TargetSpeed,
    TargetHue,
    TargetBrightness,
    TargetSaturation,
    ModTargetCount
};

constexpr int kModSlots = 2;
constexpr int kDeckCount = 16;
constexpr float kMaxLayerTransitionSeconds = 60.0f;
constexpr float kControlTransitionSeconds = 10.0f;

enum TransitionType {
    TransitionFade = 0,
    TransitionDissolve,
    TransitionZoom,
    TransitionWipe,
    TransitionRadial,
    TransitionSpin,
    TransitionSlide,
    TransitionPixelate,
    TransitionGlitch,
    TransitionBlinds,
    TransitionRipple,
    TransitionFlash,
    TransitionBlur,
    TransitionChecker,
    TransitionFrost,
    TransitionShiftRgb,
    TransitionToWhite,
    TransitionCube,
    TransitionTwitch,
    TransitionMultiTask,
    TransitionTypeCount
};

enum EffectReactMode {
    ReactParameter = 0,
    ReactGate,
    EffectReactModeCount
};

struct Resolution {
    const char* label;
    int width;
    int height;
};

constexpr Resolution kResolutions[] = {
    {"960 x 540", 960, 540},
    {"1280 x 720", 1280, 720},
    {"1920 x 1080", 1920, 1080},
    {"2560 x 1440", 2560, 1440},
    {"3840 x 2160", 3840, 2160},
};

constexpr int kResolutionCount = static_cast<int>(sizeof(kResolutions) / sizeof(kResolutions[0]));
constexpr int kDefaultResolution = 2;
constexpr int kMinPictureSide = 16;
constexpr int kMaxPictureSide = 16384;

struct PictureSize {
    int width = 1920;
    int height = 1080;
    bool operator==(const PictureSize&) const = default;
};

bool ownPictureSize(int resolution);
int checkedResolution(int resolution);
PictureSize pictureSizeOf(int resolution);
int resolutionFor(int width, int height);
std::string pictureSizeLabel(int resolution);
PictureSize fittedPictureSize(int width, int height, int longest);

const char* blendName(int mode);
int blendFromName(const std::string& name);
const char* audioBandName(int band);
const char* lfoShapeName(int shape);
int lfoShapeFromName(const std::string& name);
const char* lfoRateName(int rate);
int audioBandFromName(const std::string& name);
const char* modTargetName(int target);
int modTargetFromName(const std::string& name);
const char* transitionName(int type);
int transitionFromName(const std::string& name);
const char* reactModeName(int mode);
int reactModeFromName(const std::string& name);

struct AudioMod {
    int band = BandOff;
    int target = TargetOpacity;
    float amount = 0.5f;
    float delay = 0.0f;
    bool operator==(const AudioMod&) const = default;
};

struct Lfo {
    int shape = LfoSine;
    int rate = 4;
    float phase = 0.0f;
    int stepCount = 8;
    std::array<float, kMaxLfoSteps> steps{1.0f, 0.0f, 0.5f, 0.0f, 1.0f, 0.25f, 0.75f, 0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 1.0f, 0.25f, 0.75f, 0.0f};
    bool operator==(const Lfo&) const = default;
};

struct Modulators {
    std::array<Lfo, kLfoCount> lfos;
    std::array<float, kMacroCount> macros{};
    KnobSet knobs;
    bool operator==(const Modulators&) const = default;
};

struct ColorGrade {
    float hue = 0.0f;
    float saturation = 1.0f;
    float brightness = 0.0f;
    float contrast = 1.0f;

    bool isIdentity() const;
    bool operator==(const ColorGrade&) const = default;
};

struct EffectSlot {
    int effect = -1;
    bool enabled = true;
    float opacity = 1.0f;
    int blend = BlendNormal;
    std::array<float, kParamCount> params{0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    int reactBand = BandOff;
    int reactParam = 0;
    float reactAmount = 0.5f;
    int reactMode = ReactParameter;
    Transform transform;
    int sliceOutput = 0;
    std::uint32_t sliceId = 0;
    int sliceTarget = 0;
    std::uint32_t sliceSkip = 0;
    int sliceMirror = 0;
    int sliceMode = 0;
    int sliceGroup = 0;
    std::string resource;
    SparseArray<ParamAnimation, kParamCount> animations{};
    std::string label;
    std::uint8_t color = 0;
    bool loose = false;
    std::uint8_t rackSize = 0;
    float rackOpacity = 1.0f;
    int rackBlend = BlendNormal;
    bool rackBypass = false;
    std::string rackName;
    bool operator==(const EffectSlot&) const = default;
};

class EffectChain {
public:
    EffectChain() : slots_(static_cast<size_t>(kEffectSlots)) {}
    explicit EffectChain(size_t minimum) : slots_(minimum), minimum_(minimum) {}
    EffectChain(const EffectChain&) = default;
    EffectChain(EffectChain&&) = default;
    EffectChain& operator=(const EffectChain& other) {
        if (this != &other) {
            slots_ = other.slots_;
            settle();
        }
        return *this;
    }
    EffectChain& operator=(EffectChain&& other) noexcept {
        if (this != &other) {
            slots_ = std::move(other.slots_);
            settle();
        }
        return *this;
    }
    size_t minimum() const { return minimum_; }
    size_t size() const { return slots_.size(); }
    EffectSlot* data() { return slots_.data(); }
    const EffectSlot* data() const { return slots_.data(); }
    EffectSlot& operator[](size_t index) { return slots_[index]; }
    const EffectSlot& operator[](size_t index) const { return slots_[index]; }
    std::vector<EffectSlot>::iterator begin() { return slots_.begin(); }
    std::vector<EffectSlot>::iterator end() { return slots_.end(); }
    std::vector<EffectSlot>::const_iterator begin() const { return slots_.begin(); }
    std::vector<EffectSlot>::const_iterator end() const { return slots_.end(); }
    bool canGrow() const { return slots_.size() < static_cast<size_t>(kMaxEffectSlots); }
    bool grow() {
        if (!canGrow()) {
            return false;
        }
        slots_.emplace_back();
        return true;
    }
    void resize(size_t count) {
        if (count < minimum_) {
            count = minimum_;
        }
        if (count > static_cast<size_t>(kMaxEffectSlots)) {
            count = static_cast<size_t>(kMaxEffectSlots);
        }
        slots_.resize(count);
    }
    void insert(size_t index) {
        if (!canGrow() || index > slots_.size()) {
            return;
        }
        slots_.insert(slots_.begin() + static_cast<std::ptrdiff_t>(index), EffectSlot{});
    }
    void erase(size_t index) {
        if (index >= slots_.size()) {
            return;
        }
        slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(index));
        if (slots_.size() < minimum_) {
            slots_.resize(minimum_);
        }
    }
    void tidy() {
        while (slots_.size() > minimum_ && slots_.back().effect < 0) {
            slots_.pop_back();
        }
    }
    bool empty() const {
        for (const EffectSlot& slot : slots_) {
            if (slot.effect >= 0) {
                return false;
            }
        }
        return true;
    }
    bool operator==(const EffectChain& other) const {
        const size_t count = std::max(slots_.size(), other.slots_.size());
        static const EffectSlot none{};
        for (size_t i = 0; i < count; ++i) {
            const EffectSlot& a = i < slots_.size() ? slots_[i] : none;
            const EffectSlot& b = i < other.slots_.size() ? other.slots_[i] : none;
            if (!(a == b)) {
                return false;
            }
        }
        return true;
    }

private:
    void settle() {
        while (slots_.size() > minimum_ && slots_.back().effect < 0) {
            slots_.pop_back();
        }
        if (slots_.size() < minimum_) {
            slots_.resize(minimum_);
        }
    }

    std::vector<EffectSlot> slots_;
    size_t minimum_ = static_cast<size_t>(kEffectSlots);
};

class ClipChain : public EffectChain {
public:
    ClipChain() : EffectChain(0) {}
    ClipChain(const ClipChain&) = default;
    ClipChain& operator=(const ClipChain& other) {
        EffectChain::operator=(other);
        return *this;
    }
    ClipChain& operator=(const EffectChain& other) {
        EffectChain::operator=(other);
        return *this;
    }
    bool operator==(const ClipChain& other) const { return EffectChain::operator==(other); }
};

constexpr size_t kMaxAudioPluginKey = 1024;
constexpr size_t kMaxAudioPluginState = 256 * 1024;

struct AudioPluginSlot {
    std::string plugin;
    std::string state;
    bool bypass = false;
    bool operator==(const AudioPluginSlot&) const = default;
    bool empty() const { return plugin.empty(); }
};

constexpr size_t kMaxCellLabel = 96;

inline void clampCellLabel(std::string& text) {
    utf::clamp(text, kMaxCellLabel);
}

constexpr size_t kMaxCellNote = 400;

inline void clampCellNote(std::string& text) {
    utf::clamp(text, kMaxCellNote);
}

struct CellLabel {
    std::string text;
    std::string clip;
    bool operator==(const CellLabel&) const = default;
};

class CellLabels {
public:
    const CellLabel& operator[](size_t column) const {
        static const CellLabel none;
        return column < items_.size() ? items_[column] : none;
    }
    void set(size_t column, std::string text, std::string clip) {
        if (column >= kColumnCount) {
            return;
        }
        if (text.empty()) {
            clear(column);
            return;
        }
        if (items_.empty()) {
            items_.resize(kColumnCount);
        }
        items_[column].text = std::move(text);
        items_[column].clip = std::move(clip);
    }
    void clear(size_t column) {
        if (column >= items_.size()) {
            return;
        }
        items_[column] = CellLabel{};
        for (const CellLabel& item : items_) {
            if (!item.text.empty() || !item.clip.empty()) {
                return;
            }
        }
        items_.clear();
    }
    bool empty() const { return items_.empty(); }
    bool operator==(const CellLabels&) const = default;

private:
    std::vector<CellLabel> items_;
};

struct CellDefaults {
    ClipPlayback playback;
    ClipTransport transport;
};

inline CellDefaults& cellDefaults() {
    static CellDefaults defaults;
    return defaults;
}

inline std::array<float, kColumnCount> filledOpacity() {
    std::array<float, kColumnCount> values{};
    values.fill(1.0f);
    return values;
}

std::uint32_t nextShapeId();

template <size_t Count>
constexpr std::array<std::uint32_t, Count> numberedIds() {
    std::array<std::uint32_t, Count> ids{};
    for (size_t i = 0; i < Count; ++i) {
        ids[i] = static_cast<std::uint32_t>(i + 1);
    }
    return ids;
}

struct CellIds {
    std::array<std::uint32_t, kColumnCount> value{};
    bool operator==(const CellIds&) const { return true; }
};

struct Layer {
    std::array<int, kColumnCount> cells;
    CellLabels labels;
    std::array<ClipPlayback, kColumnCount> playback;
    std::array<ClipTransport, kColumnCount> transport;
    FollowAction autopilot{FollowKind::Hold};
    int activeColumn = -1;
    float opacity = 1.0f;
    int blend = BlendNormal;
    std::string mixer;
    bool cue = false;
    int audioOutput = 0;
    bool bypass = false;
    bool solo = false;
    float mix = 1.0f;
    int transitionType = TransitionFade;
    float transitionSeconds = 0.0f;
    bool transitionRandom = false;
    bool pilotEarly = false;
    MixBus bus = MixBus::Neutral;
    int group = 0;
    std::array<float, 3> colorA{1.0f, 0.45f, 0.0f};
    std::array<float, 3> colorB{0.0f, 0.8f, 1.0f};
    bool rainbow = false;
    float paletteBeats = 0.0f;
    bool paletteBlend = true;
    float speed = 1.0f;
    float scale = 1.0f;
    Transform transform;
    std::array<Transform, kColumnCount> clipTransform;
    std::array<ClipChain, kColumnCount> clipFx;
    std::array<float, kColumnCount> clipOpacity = filledOpacity();
    float cameraOrbit = 0.0f;
    float cameraTilt = 0.0f;
    float cameraFov = 0.0f;
    float glassRefraction = 1.0f;
    float glassDispersion = 1.0f;
    SceneLayerLook sceneLook;
    int world = 0;
    float worldX = 0.0f;
    float worldY = 0.0f;
    float worldZ = 0.0f;
    float worldYaw = 0.0f;
    float worldScale = 1.0f;
    ColorGrade grade;
    std::array<AudioMod, kModSlots> mods;
    EffectChain fx;
    bool faderStart = false;
    bool faderStop = false;
    bool ignoreColumn = false;
    int resolution = 0;
    int customWidth = 1920;
    int customHeight = 1080;
    int sizeFit = 0;
    bool locked = false;
    std::uint32_t lockedCells = 0;
    bool keepOnDeckSwitch = false;
    std::array<std::string, kColumnCount> notes;
    std::string name;
    std::uint8_t color = 0;
    std::uint32_t colorRgb = 0;
    CellIds cellIds;
    bool folded = false;
    int maskMode = 0;
    bool triggerFirst = false;
    std::array<std::uint8_t, kColumnCount> cellColors{};
    std::array<int, kColumnCount> guestOf{};
    std::array<int, kColumnCount> cellAudio = [] {
        std::array<int, kColumnCount> none{};
        none.fill(-1);
        return none;
    }();

    Layer() { cells.fill(-1); }
    void setCell(size_t column, int clip) {
        if (cells[column] != clip) {
            playback[column] = cellDefaults().playback;
            transport[column] = cellDefaults().transport;
            clipTransform[column] = Transform{};
            clipFx[column] = ClipChain{};
            clipOpacity[column] = 1.0f;
            cellColors[column] = 0;
            cellAudio[column] = -1;
            labels.clear(column);
        }
        if (clip < 0) {
            cellIds.value[column] = 0;
        } else if (cells[column] != clip || cellIds.value[column] == 0) {
            cellIds.value[column] = nextShapeId();
        }
        guestOf[column] = 0;
        cells[column] = clip;
    }
    const std::string& labelFor(size_t column, const std::string& clipName) const {
        static const std::string none;
        return labels[column].text.empty() || labels[column].clip != clipName ? none : labels[column].text;
    }
    bool operator==(const Layer&) const = default;
};

struct CellData {
    int clip = -1;
    CellLabel label;
    ClipPlayback playback;
    ClipTransport transport;
    Transform transform;
    ClipChain fx;
    float opacity = 1.0f;
    std::string note;
    std::uint8_t color = 0;
    int sound = -1;
    std::uint32_t id = 0;
};

CellData readCell(const Layer& layer, int column);
void writeCell(Layer& layer, int column, const CellData& data);
void emptyCell(Layer& layer, int column);
void shiftFollowTargets(Layer& layer, const std::vector<int>& columnMap);

struct Master {
    float level = 1.0f;
    float mix = 1.0f;
    Transform transform;
    ColorGrade grade;
    std::array<AudioMod, kModSlots> mods;
    EffectChain fx;
    std::array<std::string, kColumnCount> columnNames;
    std::array<std::uint8_t, kColumnCount> columnColors{};
    std::array<std::uint32_t, kColumnCount> columnColorRgb{};
    std::array<std::uint8_t, kColumnCount> columnQuantize{};
    std::array<std::uint16_t, kColumnCount> columnPlan{};
    std::array<std::string, kColumnCount> columnNotes;
    bool operator==(const Master&) const = default;
};

struct LayerGroup {
    MixBus bus = MixBus::Neutral;
    float opacity = 1.0f;
    int blend = BlendNormal;
    bool bypass = false;
    Transform transform;
    EffectChain fx;
    ColumnPilot pilot;
    bool solo = false;
    float speed = 1.0f;
    bool ignoreColumn = false;
    bool operator==(const LayerGroup&) const = default;
};

struct Crossfader {
    float position = 0.5f;
    CrossfaderCurve curve = CrossfaderCurve::Linear;
    bool neutralBelow = false;
    CrossfaderBehavior behavior = CrossfaderBehavior::Jump;
    float fadeSeconds = 1.0f;
    int blend = -1;
    bool operator==(const Crossfader&) const = default;
};

struct DeckData {
    Master master;
    std::array<Layer, kLayerCount> layers;
    std::array<LayerGroup, kGroupCount> groups;
    bool operator==(const DeckData&) const = default;
};

constexpr size_t kMaxTransitionSetups = 64;

struct TransitionSetup {
    std::string name;
    std::array<float, kClipValueCount> values = unsetClipValues();
    bool operator==(const TransitionSetup&) const = default;
};

struct DeckSettings {
    int transition = TransitionFade;
    std::string customTransition;
    std::array<float, kClipValueCount> transitionValues = unsetClipValues();
    std::vector<TransitionSetup> transitionSetups;
    float seconds = 1.5f;
    int beats = 4;
    bool syncBeats = false;
    bool autoCycle = false;
    int cycleBeats = 16;
    bool operator==(const DeckSettings&) const = default;
};

constexpr size_t kMaxTargetAnimations = 128;

struct TargetAnimation {
    std::string target;
    ParamAnimation anim;
    bool operator==(const TargetAnimation&) const = default;
};

constexpr std::array<int, kLayerCount> noKeptLayers() {
    std::array<int, kLayerCount> none{};
    for (int& home : none) {
        home = -1;
    }
    return none;
}

struct ShapeOrder {
    std::uint32_t epoch = 0;
    std::array<std::uint32_t, kLayerCount> layers = numberedIds<kLayerCount>();
    std::array<std::uint32_t, kColumnCount> columns = numberedIds<kColumnCount>();
    std::array<std::uint32_t, kDeckCount> decks = numberedIds<kDeckCount>();
    bool operator==(const ShapeOrder&) const = default;
};

void restartShapeOrder(ShapeOrder& order);

struct Composition {
    std::string name = "Untitled";
    float bpm = 128.0f;
    int beatsPerBar = 4;
    Modulators modulators;
    int resolution = kDefaultResolution;
    Master master;
    std::array<Layer, kLayerCount> layers;
    std::array<LayerGroup, kGroupCount> groups;
    Crossfader crossfader;
    ClipAudioMix audioMix;
    std::array<AudioPluginSlot, kAudioFxBuses> audioPlugins;
    std::uint32_t autopilotSeed = 1;
    int leadLayer = -1;
    ColumnPilot columnPilot;
    std::vector<TargetAnimation> animations;
    int layerCount = kDefaultLayerCount;
    int columnCount = kDefaultColumnCount;
    ShapeOrder order;
    std::array<int, kLayerCount> keptHome = noKeptLayers();
    int activeDeck = 0;
    std::array<bool, kDeckCount> deckUsed{true};
    std::array<std::string, kDeckCount> deckNames;
    std::array<std::uint8_t, kDeckCount> deckColors{};
    std::array<bool, kDeckCount> deckClosed{};
    HeapArray<DeckData, kDeckCount> decks;
    DeckSettings deckSettings;
    LookBook looks;
    LineUp lineup;
    LineUpProgress lineupNow;
    std::string notes;
    float clipSpeed = 1.0f;
    int clipDirection = 1;
};

int firstFilledColumn(const Layer& layer);

inline bool cellLocked(const Layer& layer, int column) {
    return column >= 0 && column < kColumnCount && column < 32 && ((layer.lockedCells >> static_cast<unsigned>(column)) & 1u) != 0;
}

inline bool cellHeld(const Layer& layer, int column) {
    return cellLocked(layer, column) || (layer.locked && column >= 0 && layer.activeColumn == column);
}

inline void setCellLocked(Layer& layer, int column, bool on) {
    if (column < 0 || column >= kColumnCount || column >= 32) {
        return;
    }
    const std::uint32_t bit = 1u << static_cast<unsigned>(column);
    layer.lockedCells = on ? (layer.lockedCells | bit) : (layer.lockedCells & ~bit);
}
float globalClipRate(const Composition& comp);

struct KeptLayer {
    int layer = 0;
    int home = 0;
};

bool hasKeptLayers(const Composition& comp);
std::vector<KeptLayer> releaseKeptLayers(Composition& comp);
void returnKeptLayers(Composition& comp, const std::vector<KeptLayer>& kept);
void dropKeptLayers(Composition& comp, int deck);

DeckData captureDeck(const Composition& comp);
DeckData storedDeck(const Composition& comp, int deck);
void restoreDeck(Composition& comp, const DeckData& deck);
DeckData emptyDeck();
bool selectDeck(Composition& comp, int index);
void normalizeDecks(Composition& comp);
std::string deckDisplayName(const Composition& comp, int index);
int nextUsedDeck(const Composition& comp, int from, int direction);
int usedDeckCount(const Composition& comp);
float transitionSeconds(const DeckSettings& settings, float bpm);
void chooseDeckTransition(DeckSettings& settings, const std::string& name);
const std::array<float, kClipValueCount>& transitionValuesOf(const DeckSettings& settings, const std::string& name);
std::array<float, kClipValueCount>& editTransitionValues(DeckSettings& settings, const std::string& name);

int replaceClipEverywhere(Composition& comp, int from, int to, bool keepPlayback);
void numberCells(Composition& comp);

int resolutionIndexFor(int width, int height);

}
