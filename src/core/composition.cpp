#include <cstdio>
#include "core/composition.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

namespace nvj {

namespace {

const char* const kBlendNames[BlendModeCount] = {"Normal", "Add", "Screen", "Multiply", "Subtract", "Difference", "Exclusion", "Overlay", "Soft Light", "Hard Light", "Lighten", "Darken", "Color Dodge", "Linear Burn", "Color Burn", "Difference I", "Cut", "Luma Key", "Luma Key I", "Luma is Alpha", "Displace", "50 Mask", "RGB", "Video Bumper"};
const char* const kBandNames[AudioBandCount] = {"Off", "Bass", "Mid", "High", "Level", "Kick", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8", "Beat", "Bar", "TC second", "TC minute", "Plugin 1", "Plugin 2", "Plugin 3", "Plugin 4", "Plugin 5", "Plugin 6", "Plugin 7", "Plugin 8", "Person present", "Person X", "Person Y", "Person size", "Person motion", "Person count", "Audio 1 Bass", "Audio 1 Mid", "Audio 1 High", "Audio 1 Level", "Audio 1 Kick", "Audio 2 Bass", "Audio 2 Mid", "Audio 2 High", "Audio 2 Level", "Audio 2 Kick", "Audio 3 Bass", "Audio 3 Mid", "Audio 3 High", "Audio 3 Level", "Audio 3 Kick", "Audio 4 Bass", "Audio 4 Mid", "Audio 4 High", "Audio 4 Level", "Audio 4 Kick", "Mixxx crossfader", "Mixxx playing", "Mixxx cue", "Group 1 sound", "Group 2 sound", "Group 3 sound", "Group 4 sound", "Group 5 sound", "Group 6 sound", "Group 7 sound", "Group 8 sound", "Pitch", "Note", "Audio 5 Bass", "Audio 5 Mid", "Audio 5 High", "Audio 5 Level", "Audio 5 Kick", "Audio 6 Bass", "Audio 6 Mid", "Audio 6 High", "Audio 6 Level", "Audio 6 Kick", "Audio 7 Bass", "Audio 7 Mid", "Audio 7 High", "Audio 7 Level", "Audio 7 Kick", "Audio 8 Bass", "Audio 8 Mid", "Audio 8 High", "Audio 8 Level", "Audio 8 Kick", "Body top X", "Body top Y", "Body left X", "Body left Y", "Body right X", "Body right Y", "Crossfader", "OSC 1", "OSC 2", "OSC 3", "OSC 4", "OSC 5", "OSC 6", "OSC 7", "OSC 8", "Snare", "Hi-hat", "Build-up", "Breakdown", "Drop"};
const char* const kLfoShapeNames[LfoShapeCount] = {"Sine", "Triangle", "Saw", "Square", "Random", "Smooth random", "Ramp down", "Short pulse", "Bounce", "Exponential rise", "Ease in and out", "Steps"};
const char* const kLfoRateNames[kLfoRateCount] = {"1/4 beat", "1/2 beat", "1 beat", "2 beats", "4 beats", "8 beats", "16 beats", "32 beats"};
const char* const kTargetNames[ModTargetCount] = {"Opacity", "Scale", "Speed", "Hue", "Brightness", "Saturation"};
const char* const kTransitionNames[TransitionTypeCount] = {"Fade", "Dissolve", "Zoom", "Wipe", "Radial", "Spin", "Slide", "Pixelate", "Glitch", "Blinds", "Ripple", "Flash", "Blur", "Checker", "Frost", "Shift RGB", "To White", "Cube", "Twitch", "MultiTask"};
const char* const kReactModeNames[EffectReactModeCount] = {"Parameter", "Gate"};

std::string lowered(const std::string& text) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower;
}

int indexByName(const char* const* names, int count, const std::string& name, int fallback) {
    const std::string wanted = lowered(name);
    for (int i = 0; i < count; ++i) {
        if (lowered(names[i]) == wanted) {
            return i;
        }
    }
    return fallback;
}

}

const char* blendName(int mode) {
    if (mode < 0 || mode >= BlendModeCount) {
        return kBlendNames[0];
    }
    return kBlendNames[mode];
}

int blendFromName(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (int i = 0; i < BlendModeCount; ++i) {
        std::string candidate = kBlendNames[i];
        std::transform(candidate.begin(), candidate.end(), candidate.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (candidate == lower) {
            return i;
        }
    }
    return BlendNormal;
}

const char* audioBandName(int band) {
    if (band < 0 || band >= AudioBandCount) {
        return kBandNames[0];
    }
    return kBandNames[band];
}

int audioBandFromName(const std::string& name) {
    return indexByName(kBandNames, AudioBandCount, name, BandOff);
}

const char* lfoShapeName(int shape) {
    if (shape < 0 || shape >= LfoShapeCount) {
        return kLfoShapeNames[0];
    }
    return kLfoShapeNames[shape];
}

int lfoShapeFromName(const std::string& name) {
    return indexByName(kLfoShapeNames, LfoShapeCount, name, LfoSine);
}

const char* lfoRateName(int rate) {
    if (rate < 0 || rate >= kLfoRateCount) {
        return kLfoRateNames[4];
    }
    return kLfoRateNames[rate];
}

const char* modTargetName(int target) {
    if (target < 0 || target >= ModTargetCount) {
        return kTargetNames[0];
    }
    return kTargetNames[target];
}

int modTargetFromName(const std::string& name) {
    return indexByName(kTargetNames, ModTargetCount, name, TargetOpacity);
}

const char* transitionName(int type) {
    if (isNamedTransition(type)) {
        return namedTransitionName(type).c_str();
    }
    if (type < 0 || type >= TransitionTypeCount) {
        return kTransitionNames[0];
    }
    return kTransitionNames[type];
}

int transitionFromName(const std::string& name) {
    const int named = namedTransition(name);
    return named >= 0 ? named : indexByName(kTransitionNames, TransitionTypeCount, name, TransitionFade);
}

const char* reactModeName(int mode) {
    if (mode < 0 || mode >= EffectReactModeCount) {
        return kReactModeNames[0];
    }
    return kReactModeNames[mode];
}

int reactModeFromName(const std::string& name) {
    return indexByName(kReactModeNames, EffectReactModeCount, name, ReactParameter);
}

std::uint32_t nextShapeId() {
    static std::atomic<std::uint32_t> next{1024};
    std::uint32_t id = next.fetch_add(1, std::memory_order_relaxed);
    if (id < 1024) {
        next.store(1025, std::memory_order_relaxed);
        id = 1024;
    }
    return id;
}

void restartShapeOrder(ShapeOrder& order) {
    order = ShapeOrder{};
    order.epoch = nextShapeId();
}

CellData readCell(const Layer& layer, int column) {
    CellData data;
    if (column < 0 || column >= kColumnCount) {
        return data;
    }
    const size_t c = static_cast<size_t>(column);
    data.clip = layer.cells[c];
    data.label = layer.labels[c];
    data.playback = layer.playback[c];
    data.transport = layer.transport[c];
    data.transform = layer.clipTransform[c];
    data.fx = layer.clipFx[c];
    data.opacity = layer.clipOpacity[c];
    data.note = layer.notes[c];
    data.color = layer.cellColors[c];
    data.sound = layer.cellAudio[c];
    data.id = layer.cellIds.value[c];
    return data;
}

void writeCell(Layer& layer, int column, const CellData& data) {
    if (column < 0 || column >= kColumnCount) {
        return;
    }
    if (data.clip < 0) {
        emptyCell(layer, column);
        return;
    }
    const size_t c = static_cast<size_t>(column);
    if (!data.note.empty() || layer.cells[c] >= 0) {
        layer.notes[c] = data.note;
    }
    layer.cells[c] = data.clip;
    layer.labels.clear(c);
    layer.labels.set(c, data.label.text, data.label.clip);
    layer.playback[c] = data.playback;
    layer.transport[c] = data.transport;
    layer.clipTransform[c] = data.transform;
    layer.clipFx[c] = data.fx;
    layer.clipOpacity[c] = data.opacity;
    layer.cellColors[c] = data.color;
    layer.cellAudio[c] = data.sound;
    layer.guestOf[c] = 0;
    layer.cellIds.value[c] = data.id != 0 ? data.id : nextShapeId();
}

void emptyCell(Layer& layer, int column) {
    if (column < 0 || column >= kColumnCount) {
        return;
    }
    const size_t c = static_cast<size_t>(column);
    layer.setCell(c, -1);
    layer.notes[c].clear();
}

void shiftFollowTargets(Layer& layer, const std::vector<int>& columnMap) {
    const auto follow = [&columnMap](FollowAction& action) {
        const bool chosen = action.kind == FollowKind::Target || action.target != 0;
        if (chosen && action.target >= 0 && action.target < static_cast<int>(columnMap.size()) && columnMap[static_cast<size_t>(action.target)] >= 0) {
            action.target = columnMap[static_cast<size_t>(action.target)];
        }
    };
    follow(layer.autopilot);
    for (ClipTransport& transport : layer.transport) {
        follow(transport.follow);
    }
}

void numberCells(Composition& comp) {
    const auto number = [](std::array<Layer, kLayerCount>& layers) {
        for (Layer& layer : layers) {
            for (size_t c = 0; c < layer.cells.size(); ++c) {
                std::uint32_t& id = layer.cellIds.value[c];
                if (layer.cells[c] < 0) {
                    id = 0;
                } else if (id == 0) {
                    id = nextShapeId();
                }
            }
        }
    };
    number(comp.layers);
    const bool kept = hasKeptLayers(comp);
    for (int d = 0; d < kDeckCount; ++d) {
        if (d == comp.activeDeck ? kept : comp.deckUsed[static_cast<size_t>(d)]) {
            number(comp.decks[static_cast<size_t>(d)].layers);
        }
    }
}

bool hasKeptLayers(const Composition& comp) {
    return std::any_of(comp.keptHome.begin(), comp.keptHome.end(), [](int home) { return home >= 0; });
}

std::vector<KeptLayer> releaseKeptLayers(Composition& comp) {
    std::vector<KeptLayer> kept;
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t i = static_cast<size_t>(l);
        const int home = comp.keptHome[i];
        comp.keptHome[i] = -1;
        if (home < 0 || home >= kDeckCount || home == comp.activeDeck) {
            continue;
        }
        comp.decks[static_cast<size_t>(home)].layers[i] = comp.layers[i];
        comp.layers[i] = comp.decks[static_cast<size_t>(comp.activeDeck)].layers[i];
        kept.push_back({l, home});
    }
    return kept;
}

void returnKeptLayers(Composition& comp, const std::vector<KeptLayer>& kept) {
    for (const KeptLayer& item : kept) {
        if (item.layer < 0 || item.layer >= kLayerCount || item.home < 0 || item.home >= kDeckCount || item.home == comp.activeDeck) {
            continue;
        }
        const size_t i = static_cast<size_t>(item.layer);
        comp.decks[static_cast<size_t>(comp.activeDeck)].layers[i] = comp.layers[i];
        comp.layers[i] = comp.decks[static_cast<size_t>(item.home)].layers[i];
        comp.keptHome[i] = item.home;
    }
}

void dropKeptLayers(Composition& comp, int deck) {
    for (size_t i = 0; i < comp.keptHome.size(); ++i) {
        if (comp.keptHome[i] == deck && deck >= 0 && deck != comp.activeDeck) {
            comp.keptHome[i] = -1;
            comp.layers[i] = comp.decks[static_cast<size_t>(comp.activeDeck)].layers[i];
        }
    }
}

DeckData captureDeck(const Composition& comp) {
    DeckData deck;
    deck.master = comp.master;
    deck.layers = comp.layers;
    deck.groups = comp.groups;
    for (size_t i = 0; i < comp.keptHome.size(); ++i) {
        if (comp.keptHome[i] >= 0) {
            deck.layers[i] = comp.decks[static_cast<size_t>(comp.activeDeck)].layers[i];
        }
    }
    return deck;
}

DeckData storedDeck(const Composition& comp, int deck) {
    if (deck == comp.activeDeck) {
        return captureDeck(comp);
    }
    if (deck < 0 || deck >= kDeckCount) {
        return DeckData{};
    }
    DeckData data = comp.decks[static_cast<size_t>(deck)];
    for (size_t i = 0; i < comp.keptHome.size(); ++i) {
        if (comp.keptHome[i] == deck) {
            data.layers[i] = comp.layers[i];
        }
    }
    return data;
}

void restoreDeck(Composition& comp, const DeckData& deck) {
    const float level = comp.master.level;
    comp.master = deck.master;
    comp.master.level = level;
    comp.layers = deck.layers;
    comp.groups = deck.groups;
}

DeckData emptyDeck() {
    return DeckData{};
}

void normalizeDecks(Composition& comp) {
    comp.activeDeck = std::clamp(comp.activeDeck, 0, kDeckCount - 1);
    comp.deckUsed[static_cast<size_t>(comp.activeDeck)] = true;
    comp.deckSettings.transition = std::clamp(comp.deckSettings.transition, 0, TransitionTypeCount - 1);
    comp.resolution = checkedResolution(comp.resolution);
    DeckSettings& settings = comp.deckSettings;
    if (!isTransitionLibraryName(settings.customTransition)) {
        settings.customTransition.clear();
    }
    const auto tidyValues = [](std::array<float, kClipValueCount>& values) {
        for (float& value : values) {
            if (value != kClipValueUnset && (!std::isfinite(value) || std::fabs(value) > 1.0e6f)) {
                value = kClipValueUnset;
            }
        }
    };
    tidyValues(settings.transitionValues);
    std::erase_if(settings.transitionSetups, [](const TransitionSetup& setup) { return !isTransitionLibraryName(setup.name); });
    if (settings.transitionSetups.size() > kMaxTransitionSetups) {
        settings.transitionSetups.resize(kMaxTransitionSetups);
    }
    for (TransitionSetup& setup : settings.transitionSetups) {
        tidyValues(setup.values);
    }
    comp.deckSettings.seconds = std::clamp(comp.deckSettings.seconds, 0.0f, 10.0f);
    comp.deckSettings.beats = std::clamp(comp.deckSettings.beats, 1, 32);
    comp.deckSettings.cycleBeats = std::clamp(comp.deckSettings.cycleBeats, 4, 128);
}

std::string customColorHex(std::uint32_t value) {
    if (!customColorSet(value)) {
        return {};
    }
    char text[8];
    std::snprintf(text, sizeof(text), "#%06x", static_cast<unsigned>(value & 0xffffffu));
    return text;
}

std::uint32_t customColorFromHex(const std::string& text) {
    std::string digits = text;
    if (!digits.empty() && digits.front() == '#') {
        digits.erase(0, 1);
    }
    if (digits.size() != 6) {
        return 0;
    }
    std::uint32_t value = 0;
    for (char ch : digits) {
        int digit = -1;
        if (ch >= '0' && ch <= '9') {
            digit = ch - '0';
        } else if (ch >= 'a' && ch <= 'f') {
            digit = ch - 'a' + 10;
        } else if (ch >= 'A' && ch <= 'F') {
            digit = ch - 'A' + 10;
        }
        if (digit < 0) {
            return 0;
        }
        value = value * 16u + static_cast<std::uint32_t>(digit);
    }
    return kCustomColorFlag | value;
}

bool selectDeck(Composition& comp, int index) {
    if (index < 0 || index >= kDeckCount || index == comp.activeDeck) {
        return false;
    }
    const size_t from = static_cast<size_t>(comp.activeDeck);
    const size_t to = static_cast<size_t>(index);
    std::vector<KeptLayer> kept;
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t i = static_cast<size_t>(l);
        if (comp.layers[i].keepOnDeckSwitch) {
            kept.push_back({l, comp.keptHome[i] >= 0 ? comp.keptHome[i] : comp.activeDeck});
        }
    }
    releaseKeptLayers(comp);
    comp.decks[from] = captureDeck(comp);
    comp.deckUsed[from] = true;
    if (!comp.deckUsed[to]) {
        comp.decks[to] = emptyDeck();
        comp.deckUsed[to] = true;
    }
    restoreDeck(comp, comp.decks[to]);
    comp.activeDeck = index;
    returnKeptLayers(comp, kept);
    return true;
}

std::string deckDisplayName(const Composition& comp, int index) {
    if (index < 0 || index >= kDeckCount) {
        return std::string();
    }
    const std::string& name = comp.deckNames[static_cast<size_t>(index)];
    if (!name.empty()) {
        return name;
    }
    return "Deck " + std::to_string(index + 1);
}

int nextUsedDeck(const Composition& comp, int from, int direction) {
    const int step = direction >= 0 ? 1 : -1;
    for (int i = 1; i <= kDeckCount; ++i) {
        const int candidate = ((from + step * i) % kDeckCount + kDeckCount) % kDeckCount;
        if (comp.deckUsed[static_cast<size_t>(candidate)]) {
            return candidate;
        }
    }
    return from;
}

int usedDeckCount(const Composition& comp) {
    int count = 0;
    for (bool used : comp.deckUsed) {
        count += used ? 1 : 0;
    }
    return count;
}

float transitionSeconds(const DeckSettings& settings, float bpm) {
    if (settings.syncBeats) {
        return static_cast<float>(settings.beats) * 60.0f / std::max(bpm, 20.0f);
    }
    return settings.seconds;
}

void chooseDeckTransition(DeckSettings& settings, const std::string& name) {
    if (settings.customTransition == name) {
        return;
    }
    if (!settings.customTransition.empty()) {
        const std::string before = std::exchange(settings.customTransition, std::string());
        editTransitionValues(settings, before) = settings.transitionValues;
    }
    settings.transitionValues = transitionValuesOf(settings, name);
    settings.customTransition = name;
    std::erase_if(settings.transitionSetups, [&name](const TransitionSetup& setup) { return setup.name == name || setup.values == unsetClipValues(); });
}

const std::array<float, kClipValueCount>& transitionValuesOf(const DeckSettings& settings, const std::string& name) {
    static const std::array<float, kClipValueCount> unset = unsetClipValues();
    if (name.empty()) {
        return unset;
    }
    if (name == settings.customTransition) {
        return settings.transitionValues;
    }
    for (const TransitionSetup& setup : settings.transitionSetups) {
        if (setup.name == name) {
            return setup.values;
        }
    }
    return unset;
}

std::array<float, kClipValueCount>& editTransitionValues(DeckSettings& settings, const std::string& name) {
    if (name.empty() || name == settings.customTransition) {
        return settings.transitionValues;
    }
    for (TransitionSetup& setup : settings.transitionSetups) {
        if (setup.name == name) {
            return setup.values;
        }
    }
    if (settings.transitionSetups.size() >= kMaxTransitionSetups) {
        settings.transitionSetups.erase(settings.transitionSetups.begin());
    }
    settings.transitionSetups.push_back({name, unsetClipValues()});
    return settings.transitionSetups.back().values;
}

bool ColorGrade::isIdentity() const {
    return std::fabs(hue) < 1e-4f && std::fabs(saturation - 1.0f) < 1e-4f && std::fabs(brightness) < 1e-4f && std::fabs(contrast - 1.0f) < 1e-4f;
}

namespace {

constexpr int kOwnSizeFlag = 1 << 30;
constexpr int kSideBits = 15;
constexpr int kSideMask = (1 << kSideBits) - 1;

}

bool ownPictureSize(int resolution) {
    if (resolution < kOwnSizeFlag) {
        return false;
    }
    const int width = (resolution >> kSideBits) & kSideMask;
    const int height = resolution & kSideMask;
    return width >= kMinPictureSide && width <= kMaxPictureSide && height >= kMinPictureSide && height <= kMaxPictureSide;
}

int checkedResolution(int resolution) {
    return (resolution >= 0 && resolution < kResolutionCount) || ownPictureSize(resolution) ? resolution : kDefaultResolution;
}

PictureSize pictureSizeOf(int resolution) {
    if (ownPictureSize(resolution)) {
        return {(resolution >> kSideBits) & kSideMask, resolution & kSideMask};
    }
    const Resolution& preset = kResolutions[checkedResolution(resolution)];
    return {preset.width, preset.height};
}

int resolutionFor(int width, int height) {
    for (int i = 0; i < kResolutionCount; ++i) {
        if (kResolutions[i].width == width && kResolutions[i].height == height) {
            return i;
        }
    }
    if (width < kMinPictureSide || height < kMinPictureSide || width > kMaxPictureSide || height > kMaxPictureSide) {
        return kDefaultResolution;
    }
    return kOwnSizeFlag | (width << kSideBits) | height;
}

std::string pictureSizeLabel(int resolution) {
    const PictureSize size = pictureSizeOf(resolution);
    return std::to_string(size.width) + " x " + std::to_string(size.height);
}

PictureSize fittedPictureSize(int width, int height, int longest) {
    const double scale = static_cast<double>(longest) / static_cast<double>(std::max({width, height, 1}));
    const auto side = [scale](int pixels) { return std::max(static_cast<int>(std::lround(pixels * scale)), kMinPictureSide); };
    return {side(width), side(height)};
}

int resolutionIndexFor(int width, int height) {
    for (int i = 0; i < kResolutionCount; ++i) {
        if (kResolutions[i].width == width && kResolutions[i].height == height) {
            return i;
        }
    }
    return kDefaultResolution;
}

int firstFilledColumn(const Layer& layer) {
    for (int c = 0; c < kColumnCount; ++c) {
        if (layer.cells[static_cast<size_t>(c)] >= 0) {
            return c;
        }
    }
    return -1;
}

float globalClipRate(const Composition& comp) {
    const float speed = std::isfinite(comp.clipSpeed) ? std::clamp(comp.clipSpeed, kMinClipSpeed, kMaxClipSpeed) : 1.0f;
    const int direction = std::clamp(comp.clipDirection, -1, 1);
    return speed * static_cast<float>(direction);
}

int replaceClipEverywhere(Composition& comp, int from, int to, bool keepPlayback) {
    if (from < 0 || to < 0 || from == to) {
        return 0;
    }
    auto rewrite = [&](std::array<Layer, kLayerCount>& layers) {
        int changed = 0;
        for (Layer& layer : layers) {
            for (size_t c = 0; c < kColumnCount; ++c) {
                if (layer.cells[c] != from) {
                    continue;
                }
                if (keepPlayback) {
                    layer.cells[c] = to;
                } else {
                    layer.setCell(c, to);
                }
                ++changed;
            }
        }
        return changed;
    };
    int total = rewrite(comp.layers);
    for (size_t d = 0; d < kDeckCount; ++d) {
        const int inDeck = rewrite(comp.decks[d].layers);
        if (static_cast<int>(d) != comp.activeDeck) {
            total += inDeck;
        }
    }
    return total;
}

}
