#include "core/looks.hpp"

#include "core/composition_shape.hpp"
#include "render/effect_library.hpp"
#include "scene3d/scene_look.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace nvj {

namespace {

bool effectField(LiveField field) {
    return field == LiveField::EffectEnabled || field == LiveField::EffectOpacity || field == LiveField::EffectParam || field == LiveField::EffectMove;
}

bool switchField(LiveField field) {
    return field == LiveField::Blend || field == LiveField::Bypass || field == LiveField::Solo || field == LiveField::EffectEnabled;
}

bool turnKey(const LiveKey& key) {
    if (key.field == LiveField::EffectMove) {
        return key.param >= 4;
    }
    return key.field == LiveField::Rotation || key.field == LiveField::RotationX || key.field == LiveField::RotationY || key.field == LiveField::CameraOrbit || key.field == LiveField::WorldYaw;
}

const EffectDef* effectOf(int effect) {
    const std::vector<EffectDef>& library = effectLibrary();
    return effect >= 0 && effect < static_cast<int>(library.size()) ? &library[static_cast<size_t>(effect)] : nullptr;
}

LookTravel travelOf(const LiveKey& key, int effect) {
    if (switchField(key.field)) {
        return LookTravel::Switch;
    }
    if (turnKey(key)) {
        return LookTravel::Turn;
    }
    if (key.field == LiveField::Hue) {
        return LookTravel::Hue;
    }
    if (key.field == LiveField::EffectParam) {
        const EffectDef* def = effectOf(effect);
        if (def && key.param < def->display.size() && def->display[key.param].kind != 0) {
            return LookTravel::Switch;
        }
    }
    return LookTravel::Even;
}

int rowOf(const Composition& comp, std::uint32_t id) {
    for (int i = 0; i < std::min(comp.layerCount, kLayerCount); ++i) {
        if (comp.order.layers[static_cast<size_t>(i)] == id) {
            return i;
        }
    }
    return -1;
}

template <typename Use>
bool withPart(Composition& comp, LookWhere where, std::uint32_t id, Use use) {
    if (where == LookWhere::Layer) {
        const int row = rowOf(comp, id);
        return row >= 0 && use(comp.layers[static_cast<size_t>(row)]);
    }
    if (where == LookWhere::Group) {
        return id < static_cast<std::uint32_t>(kGroupCount) && use(comp.groups[id]);
    }
    return use(comp.master);
}

template <typename Use>
bool withPart(const Composition& comp, LookWhere where, std::uint32_t id, Use use) {
    if (where == LookWhere::Layer) {
        const int row = rowOf(comp, id);
        return row >= 0 && use(comp.layers[static_cast<size_t>(row)]);
    }
    if (where == LookWhere::Group) {
        return id < static_cast<std::uint32_t>(kGroupCount) && use(comp.groups[id]);
    }
    return use(comp.master);
}

template <typename Use>
bool withStored(Composition& comp, int deck, LookWhere where, std::uint32_t id, Use use) {
    DeckData& data = comp.decks[static_cast<size_t>(std::clamp(deck, 0, kDeckCount - 1))];
    if (where == LookWhere::Layer) {
        const int row = rowOf(comp, id);
        return row >= 0 && use(data.layers[static_cast<size_t>(row)]);
    }
    if (where == LookWhere::Group) {
        return id < static_cast<std::uint32_t>(kGroupCount) && use(data.groups[id]);
    }
    return use(data.master);
}

bool sameEffect(const EffectChain& chain, const LookStep& step) {
    return !effectField(step.key.field) || (step.key.slot < chain.size() && chain[step.key.slot].effect == step.effect);
}

template <typename Part>
bool put(Part& part, LookStep& step, double value) {
    if (step.held) {
        return false;
    }
    double current = 0.0;
    if (!sameEffect(part.fx, step) || !liveValue(part, step.key, current) || current != step.shown) {
        step.held = true;
        return false;
    }
    setLiveValue(part, step.key, value);
    liveValue(part, step.key, step.shown);
    return true;
}

template <typename Part>
LookPart capturePart(const Part& part, LookWhere where, std::uint32_t id, int row) {
    LookPart result;
    result.where = where;
    result.id = id;
    result.row = row;
    std::vector<LiveValue> values;
    readLiveValues(part, values);
    for (const LiveValue& item : values) {
        if (lookShareOf(where, item.key.field) == 0) {
            continue;
        }
        if (effectField(item.key.field)) {
            const EffectDef* def = effectOf(part.fx[item.key.slot].effect);
            if (!def || (item.key.field == LiveField::EffectParam && item.key.param >= def->paramCount())) {
                continue;
            }
        }
        result.values.push_back(item);
    }
    for (size_t s = 0; s < part.fx.size(); ++s) {
        const EffectSlot& slot = part.fx[s];
        const EffectDef* def = slot.loose ? nullptr : effectOf(slot.effect);
        if (def) {
            result.effects.push_back({static_cast<std::uint8_t>(s), def->name});
        }
    }
    return result;
}

std::array<int, kMaxEffectSlots> matchEffects(const std::vector<LookEffect>& stored, const EffectChain& chain) {
    std::array<int, kMaxEffectSlots> slots{};
    slots.fill(-1);
    std::array<bool, kMaxEffectSlots> taken{};
    const auto nameAt = [&chain](size_t slot) {
        const EffectDef* def = slot < chain.size() && !chain[slot].loose ? effectOf(chain[slot].effect) : nullptr;
        return def ? &def->name : nullptr;
    };
    for (const LookEffect& effect : stored) {
        const std::string* here = nameAt(effect.slot);
        if (effect.slot < slots.size() && here && *here == effect.name) {
            slots[effect.slot] = effect.slot;
            taken[effect.slot] = true;
        }
    }
    for (const LookEffect& effect : stored) {
        if (effect.slot >= slots.size() || slots[effect.slot] >= 0) {
            continue;
        }
        for (size_t s = 0; s < std::min(chain.size(), taken.size()); ++s) {
            const std::string* here = nameAt(s);
            if (!taken[s] && here && *here == effect.name) {
                slots[effect.slot] = static_cast<int>(s);
                taken[s] = true;
                break;
            }
        }
    }
    return slots;
}

bool partShared(const LookPart& part, std::uint32_t shares) {
    if (!part.used) {
        return false;
    }
    if (part.where == LookWhere::Group) {
        return (shares & LookGroups) != 0;
    }
    if (part.where == LookWhere::Master) {
        return (shares & LookMaster) != 0;
    }
    return true;
}

template <typename Part>
void planPart(const LookPart& stored, std::uint32_t shares, const Part& now, LookPlan& plan) {
    const bool effects = (shares & LookEffects) != 0;
    const std::array<int, kMaxEffectSlots> slots = effects ? matchEffects(stored.effects, now.fx) : std::array<int, kMaxEffectSlots>{};
    if (effects) {
        for (const LookEffect& effect : stored.effects) {
            if (effect.slot < slots.size() && slots[effect.slot] < 0) {
                plan.gaps.push_back({stored.where, stored.row, stored.name, effect.name});
            }
        }
    }
    for (const LiveValue& item : stored.values) {
        if ((lookShareOf(stored.where, item.key.field) & shares) == 0) {
            continue;
        }
        LookStep step;
        step.where = stored.where;
        step.id = stored.id;
        step.key = item.key;
        if (effectField(item.key.field)) {
            if (item.key.slot >= slots.size() || slots[item.key.slot] < 0) {
                continue;
            }
            step.key.slot = static_cast<std::uint8_t>(slots[item.key.slot]);
            step.effect = now.fx[step.key.slot].effect;
        }
        if (!liveValue(now, step.key, step.from)) {
            continue;
        }
        step.travel = travelOf(step.key, step.effect);
        step.to = item.value;
        step.shown = step.from;
        plan.steps.push_back(step);
    }
}

std::uint64_t spotOf(const LookStep& step) {
    return static_cast<std::uint64_t>(step.id) << 32 | static_cast<std::uint64_t>(step.where) << 24 | static_cast<std::uint64_t>(step.key.field) << 16 | static_cast<std::uint64_t>(step.key.slot) << 8 | static_cast<std::uint64_t>(step.key.param);
}

double wrapped(double value, double limit, double span) {
    if (value > limit) {
        return value - span;
    }
    return value < -limit ? value + span : value;
}

}

int lookIndex(const LookBook& book, std::uint32_t id) {
    for (size_t i = 0; i < book.list.size(); ++i) {
        if (id != 0 && book.list[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::uint32_t lookShareOf(LookWhere where, LiveField field) {
    switch (field) {
    case LiveField::Opacity:
    case LiveField::Mix:
    case LiveField::Speed:
    case LiveField::Blend:
    case LiveField::Bypass:
    case LiveField::Solo:
        return LookFaders;
    case LiveField::Hue:
    case LiveField::Saturation:
    case LiveField::Brightness:
    case LiveField::Contrast:
    case LiveField::ColorA:
    case LiveField::ColorB:
        return LookColors;
    case LiveField::Scale:
    case LiveField::CameraOrbit:
    case LiveField::CameraTilt:
    case LiveField::CameraFov:
    case LiveField::GlassRefraction:
    case LiveField::GlassDispersion:
    case LiveField::SceneLookPart:
    case LiveField::WorldX:
    case LiveField::WorldY:
    case LiveField::WorldZ:
    case LiveField::WorldYaw:
    case LiveField::WorldScale:
        return where == LookWhere::Layer ? LookPlace : 0u;
    case LiveField::MoveX:
    case LiveField::MoveY:
    case LiveField::SizeX:
    case LiveField::SizeY:
    case LiveField::Rotation:
    case LiveField::RotationX:
    case LiveField::RotationY:
        return LookPlace;
    case LiveField::EffectEnabled:
    case LiveField::EffectOpacity:
    case LiveField::EffectParam:
    case LiveField::EffectMove:
        return LookEffects;
    case LiveField::Bus:
    case LiveField::TransitionSeconds:
    case LiveField::PilotKind:
    case LiveField::ClipOpacity:
    case LiveField::ClipSpeed:
    case LiveField::ClipLoop:
    case LiveField::ClipMove:
    case LiveField::ClipValue:
        return 0u;
    }
    return 0u;
}

double clampedLiveValue(const LiveKey& key, double value) {
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    const auto within = [value](double low, double high) { return std::clamp(value, low, high); };
    const auto moved = [&within](int field) {
        if (field < 2) {
            return within(-kTransformMaxShift, kTransformMaxShift);
        }
        return field < 4 ? within(kTransformMinScale, kTransformMaxScale) : within(-kTransformMaxRotation, kTransformMaxRotation);
    };
    switch (key.field) {
    case LiveField::Speed:
        return within(0.1, 4.0);
    case LiveField::Scale:
        return within(0.25, 4.0);
    case LiveField::Blend:
        return within(0.0, BlendModeCount - 1);
    case LiveField::Bypass:
    case LiveField::Solo:
    case LiveField::EffectEnabled:
        return value >= 0.5 ? 1.0 : 0.0;
    case LiveField::Hue:
    case LiveField::Brightness:
        return within(-0.5, 0.5);
    case LiveField::Saturation:
        return within(0.0, 2.0);
    case LiveField::Contrast:
        return within(0.5, 2.0);
    case LiveField::CameraOrbit:
    case LiveField::WorldYaw:
        return within(-180.0, 180.0);
    case LiveField::CameraTilt:
        return within(-60.0, 60.0);
    case LiveField::CameraFov:
        return within(-30.0, 30.0);
    case LiveField::GlassRefraction:
    case LiveField::GlassDispersion:
        return within(0.0, kLayerGlassMax);
    case LiveField::SceneLookPart: {
        const SceneLayerControl& control = sceneLayerControls()[std::min<size_t>(key.param, sceneLayerControls().size() - 1)];
        return within(control.low, control.high);
    }
    case LiveField::WorldX:
    case LiveField::WorldY:
    case LiveField::WorldZ:
        return within(-4.0, 4.0);
    case LiveField::WorldScale:
        return within(0.1, 4.0);
    case LiveField::MoveX:
    case LiveField::MoveY:
        return moved(0);
    case LiveField::SizeX:
    case LiveField::SizeY:
        return moved(2);
    case LiveField::Rotation:
    case LiveField::RotationX:
    case LiveField::RotationY:
        return moved(4);
    case LiveField::EffectMove:
        return moved(key.param);
    default:
        return within(0.0, 1.0);
    }
}

size_t lookBytes(const LookBook& book) {
    size_t total = book.list.size() * sizeof(Look);
    for (const Look& look : book.list) {
        if (!look.data) {
            continue;
        }
        for (const LookPart& part : look.data->parts) {
            total += sizeof(LookPart) + part.values.size() * sizeof(LiveValue) + part.effects.size() * sizeof(LookEffect);
        }
    }
    return total;
}

std::shared_ptr<const LookData> captureLook(const Composition& comp) {
    auto data = std::make_shared<LookData>();
    for (int i = 0; i < std::min(comp.layerCount, kLayerCount); ++i) {
        const size_t row = static_cast<size_t>(i);
        LookPart part = capturePart(comp.layers[row], LookWhere::Layer, comp.order.layers[row], i);
        part.name = comp.layers[row].name;
        data->parts.push_back(std::move(part));
    }
    for (int g = 0; g < kGroupCount; ++g) {
        data->parts.push_back(capturePart(comp.groups[static_cast<size_t>(g)], LookWhere::Group, static_cast<std::uint32_t>(g), g));
    }
    data->parts.push_back(capturePart(comp.master, LookWhere::Master, 0, 0));
    return data;
}

std::shared_ptr<const LookData> lookWithPart(const LookData& data, size_t part, bool used) {
    auto copy = std::make_shared<LookData>(data);
    if (part < copy->parts.size()) {
        copy->parts[part].used = used;
    }
    return copy;
}

std::uint32_t storeLook(Composition& comp, const std::string& name) {
    if (comp.looks.list.size() >= kMaxLooks) {
        return 0;
    }
    std::uint32_t highest = 0;
    for (const Look& look : comp.looks.list) {
        highest = std::max(highest, look.id);
    }
    Look look;
    look.id = highest + 1;
    look.name = name;
    if (!comp.looks.list.empty()) {
        const Look& near = comp.looks.list.back();
        look.time = near.time;
        look.beats = near.beats;
        look.even = near.even;
        look.shares = near.shares;
    }
    look.data = captureLook(comp);
    comp.looks.list.push_back(look);
    normalizeLooks(comp.looks);
    return look.id;
}

bool storeLookAgain(Composition& comp, std::uint32_t id) {
    const int index = lookIndex(comp.looks, id);
    if (index < 0) {
        return false;
    }
    Look& look = comp.looks.list[static_cast<size_t>(index)];
    auto data = std::make_shared<LookData>(*captureLook(comp));
    if (look.data) {
        for (LookPart& part : data->parts) {
            for (const LookPart& before : look.data->parts) {
                if (before.where == part.where && before.id == part.id) {
                    part.used = before.used;
                }
            }
        }
    }
    look.data = std::move(data);
    return true;
}

bool removeLook(LookBook& book, std::uint32_t id) {
    const size_t before = book.list.size();
    std::erase_if(book.list, [id](const Look& look) { return look.id == id; });
    normalizeLooks(book);
    return book.list.size() != before;
}

bool moveLook(LookBook& book, int from, int to) {
    const int count = static_cast<int>(book.list.size());
    if (from < 0 || to < 0 || from >= count || to >= count || from == to) {
        return false;
    }
    Look taken = std::move(book.list[static_cast<size_t>(from)]);
    book.list.erase(book.list.begin() + from);
    book.list.insert(book.list.begin() + to, std::move(taken));
    return true;
}

void normalizeLooks(LookBook& book) {
    std::erase_if(book.list, [](const Look& look) { return !look.data; });
    if (book.list.size() > kMaxLooks) {
        book.list.resize(kMaxLooks);
    }
    for (Look& look : book.list) {
        utf::clamp(look.name, kMaxLookName);
        look.time = std::isfinite(look.time) ? std::clamp(look.time, 0.0f, look.beats ? kMaxLookBeats : kMaxLookSeconds) : 0.0f;
        look.shares &= LookEverything;
        look.color = look.color < kCellColorCount ? look.color : std::uint8_t{0};
    }
    if (lookIndex(book, book.from) < 0) {
        book.from = 0;
    }
    if (lookIndex(book, book.to) < 0) {
        book.to = 0;
    }
}

LookPlan planLook(const Composition& comp, const Look& look) {
    LookPlan plan;
    if (!look.data) {
        return plan;
    }
    for (const LookPart& part : look.data->parts) {
        if (!partShared(part, look.shares)) {
            continue;
        }
        const bool found = withPart(comp, part.where, part.id, [&](const auto& now) {
            planPart(part, look.shares, now, plan);
            return true;
        });
        if (!found) {
            plan.gaps.push_back({part.where, part.row, part.name, std::string()});
        }
    }
    return plan;
}

LookPlan planLookBlend(const Composition& comp, const Look& from, const Look& to) {
    LookPlan plan = planLook(comp, from);
    const LookPlan other = planLook(comp, to);
    std::unordered_map<std::uint64_t, double> ends;
    ends.reserve(other.steps.size());
    for (const LookStep& step : other.steps) {
        ends.emplace(spotOf(step), step.to);
    }
    std::vector<LookStep> shared;
    shared.reserve(plan.steps.size());
    for (const LookStep& step : plan.steps) {
        const auto end = ends.find(spotOf(step));
        if (end == ends.end()) {
            continue;
        }
        LookStep joined = step;
        joined.from = step.to;
        joined.to = end->second;
        shared.push_back(joined);
    }
    plan.steps = std::move(shared);
    for (const LookGap& gap : other.gaps) {
        if (std::find(plan.gaps.begin(), plan.gaps.end(), gap) == plan.gaps.end()) {
            plan.gaps.push_back(gap);
        }
    }
    return plan;
}

double lookValue(const LookStep& step, float share) {
    if (share <= 0.0f) {
        return step.from;
    }
    if (share >= 1.0f) {
        return step.to;
    }
    const double part = static_cast<double>(share);
    switch (step.travel) {
    case LookTravel::Switch:
        return part >= 0.5 ? step.to : step.from;
    case LookTravel::Turn: {
        const bool half = step.key.field == LiveField::CameraOrbit || step.key.field == LiveField::WorldYaw;
        const double limit = half ? 180.0 : static_cast<double>(kTransformMaxRotation);
        const double value = step.from + std::remainder(step.to - step.from, 360.0) * part;
        return wrapped(value, limit, 360.0);
    }
    case LookTravel::Hue:
        return wrapped(step.from + std::remainder(step.to - step.from, 1.0) * part, 0.5, 1.0);
    case LookTravel::Even:
        break;
    }
    return step.from + (step.to - step.from) * part;
}

void applyLook(Composition& comp, LookPlan& plan, float share) {
    for (LookStep& step : plan.steps) {
        withPart(comp, step.where, step.id, [&](auto& part) { return put(part, step, lookValue(step, share)); });
    }
}

float LookPlayer::shareOf(const Fade& fade) {
    const float share = static_cast<float>(std::clamp(fade.done, 0.0, 1.0));
    return fade.even || share <= 0.0f || share >= 1.0f ? share : share * share * (3.0f - 2.0f * share);
}

void LookPlayer::start(LookPlan plan, const Composition& comp, const Look& look) {
    std::unordered_set<std::uint64_t> taken;
    taken.reserve(fades_.empty() ? 0 : plan.steps.size());
    for (size_t i = 0; !fades_.empty() && i < plan.steps.size(); ++i) {
        taken.insert(spotOf(plan.steps[i]));
    }
    for (Fade& fade : fades_) {
        std::erase_if(fade.plan.steps, [&taken](const LookStep& old) { return taken.contains(spotOf(old)); });
    }
    std::erase_if(fades_, [](const Fade& fade) { return fade.plan.steps.empty(); });
    if (fades_.size() >= kMaxFades) {
        fades_.erase(fades_.begin());
    }
    std::erase_if(plan.steps, [](const LookStep& step) { return step.from == step.to; });
    Fade fade;
    fade.plan = std::move(plan);
    fade.look = look.id;
    fade.epoch = comp.order.epoch;
    fade.deck = comp.activeDeck;
    fade.length = static_cast<double>(look.time);
    fade.beats = look.beats;
    fade.even = look.even;
    last_ = look.id;
    fades_.push_back(std::move(fade));
}

void LookPlayer::leaveDeck(Composition& comp, Fade& fade) {
    for (LookStep& step : fade.plan.steps) {
        withStored(comp, fade.deck, step.where, step.id, [&](auto& part) { return put(part, step, step.to); });
    }
}

void LookPlayer::advance(Composition& comp, double dt, float bpm) {
    for (size_t i = 0; i < fades_.size();) {
        Fade& fade = fades_[i];
        bool over = false;
        if (fade.epoch != comp.order.epoch) {
            over = true;
        } else if (fade.deck != comp.activeDeck) {
            leaveDeck(comp, fade);
            over = true;
        } else {
            const double moved = fade.beats ? dt * static_cast<double>(std::max(bpm, 1.0f)) / 60.0 : dt;
            fade.done = fade.length > 0.0 ? fade.done + moved / fade.length : 1.0;
            applyLook(comp, fade.plan, shareOf(fade));
            over = fade.done >= 1.0;
        }
        if (over) {
            fades_.erase(fades_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void LookPlayer::finish(Composition& comp) {
    for (Fade& fade : fades_) {
        fade.done = 1.0;
        fade.length = 0.0;
    }
    advance(comp, 0.0, comp.bpm);
}

void LookPlayer::followDecks(const std::vector<int>& decks) {
    for (Fade& fade : fades_) {
        fade.deck = movedIndex(decks, fade.deck);
    }
}

void LookPlayer::stop() {
    fades_.clear();
}

bool LookPlayer::runs(std::uint32_t look) const {
    return std::any_of(fades_.begin(), fades_.end(), [look](const Fade& fade) { return fade.look == look; });
}

float LookPlayer::share() const {
    return fades_.empty() ? 1.0f : static_cast<float>(std::clamp(fades_.back().done, 0.0, 1.0));
}

}
