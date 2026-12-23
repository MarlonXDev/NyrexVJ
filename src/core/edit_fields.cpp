#include "core/edit_fields.hpp"

#include "render/effect_library.hpp"

#include <iterator>
#include <type_traits>

namespace nvj {

namespace {

constexpr LiveField kTransformFields[] = {LiveField::MoveX, LiveField::MoveY, LiveField::SizeX, LiveField::SizeY, LiveField::Rotation, LiveField::RotationX, LiveField::RotationY};
constexpr LiveField kGradeFields[] = {LiveField::Hue, LiveField::Saturation, LiveField::Brightness, LiveField::Contrast};
constexpr LiveField kLayerFields[] = {LiveField::Opacity, LiveField::Mix, LiveField::Speed, LiveField::Scale, LiveField::Blend, LiveField::Bypass, LiveField::Solo, LiveField::Bus, LiveField::TransitionSeconds, LiveField::PilotKind, LiveField::CameraOrbit, LiveField::CameraTilt, LiveField::CameraFov, LiveField::GlassRefraction, LiveField::GlassDispersion, LiveField::WorldX, LiveField::WorldY, LiveField::WorldZ, LiveField::WorldYaw, LiveField::WorldScale};
constexpr LiveField kGroupFields[] = {LiveField::Opacity, LiveField::Speed, LiveField::Blend, LiveField::Bypass, LiveField::Solo, LiveField::Bus};

template <typename Move, typename Use>
bool useTransform(Move& transform, LiveField field, Use use);

template <typename Move, typename Use>
bool useTransformPart(Move& transform, std::uint8_t part, Use use) {
    return part < std::size(kTransformFields) && useTransform(transform, kTransformFields[part], use);
}

template <typename Move, typename Use>
bool useTransform(Move& transform, LiveField field, Use use) {
    switch (field) {
    case LiveField::MoveX:
        use(transform.x);
        return true;
    case LiveField::MoveY:
        use(transform.y);
        return true;
    case LiveField::SizeX:
        use(transform.scaleX);
        return true;
    case LiveField::SizeY:
        use(transform.scaleY);
        return true;
    case LiveField::Rotation:
        use(transform.rotation);
        return true;
    case LiveField::RotationX:
        use(transform.rotationX);
        return true;
    case LiveField::RotationY:
        use(transform.rotationY);
        return true;
    default:
        return false;
    }
}

template <typename Chain, typename Use>
bool useEffect(Chain& chain, const LiveKey& key, Use use) {
    if (key.slot >= chain.size()) {
        return false;
    }
    auto& slot = chain[key.slot];
    if (slot.effect < 0 || slot.loose) {
        return false;
    }
    switch (key.field) {
    case LiveField::EffectEnabled:
        use(slot.enabled);
        return true;
    case LiveField::EffectOpacity:
        use(slot.opacity);
        return true;
    case LiveField::EffectParam:
        if (key.param >= slot.params.size()) {
            return false;
        }
        use(slot.params[key.param]);
        return true;
    case LiveField::EffectMove:
        return key.param < kEffectMoveCount && useTransform(slot.transform, kTransformFields[key.param], use);
    default:
        return false;
    }
}

template <typename Grade, typename Use>
bool useGrade(Grade& grade, LiveField field, Use use) {
    switch (field) {
    case LiveField::Hue:
        use(grade.hue);
        return true;
    case LiveField::Saturation:
        use(grade.saturation);
        return true;
    case LiveField::Brightness:
        use(grade.brightness);
        return true;
    case LiveField::Contrast:
        use(grade.contrast);
        return true;
    default:
        return false;
    }
}

template <typename Part, typename Use>
bool useLayer(Part& layer, const LiveKey& key, Use use) {
    switch (key.field) {
    case LiveField::Opacity:
        use(layer.opacity);
        return true;
    case LiveField::Mix:
        use(layer.mix);
        return true;
    case LiveField::Speed:
        use(layer.speed);
        return true;
    case LiveField::Scale:
        use(layer.scale);
        return true;
    case LiveField::Blend:
        use(layer.blend);
        return true;
    case LiveField::Bypass:
        use(layer.bypass);
        return true;
    case LiveField::Solo:
        use(layer.solo);
        return true;
    case LiveField::Bus:
        use(layer.bus);
        return true;
    case LiveField::TransitionSeconds:
        use(layer.transitionSeconds);
        return true;
    case LiveField::PilotKind:
        use(layer.autopilot.kind);
        return true;
    case LiveField::CameraOrbit:
        use(layer.cameraOrbit);
        return true;
    case LiveField::CameraTilt:
        use(layer.cameraTilt);
        return true;
    case LiveField::CameraFov:
        use(layer.cameraFov);
        return true;
    case LiveField::GlassRefraction:
        use(layer.glassRefraction);
        return true;
    case LiveField::GlassDispersion:
        use(layer.glassDispersion);
        return true;
    case LiveField::WorldX:
        use(layer.worldX);
        return true;
    case LiveField::WorldY:
        use(layer.worldY);
        return true;
    case LiveField::WorldZ:
        use(layer.worldZ);
        return true;
    case LiveField::WorldYaw:
        use(layer.worldYaw);
        return true;
    case LiveField::WorldScale:
        use(layer.worldScale);
        return true;
    case LiveField::ColorA:
        if (key.slot >= layer.colorA.size()) {
            return false;
        }
        use(layer.colorA[key.slot]);
        return true;
    case LiveField::ColorB:
        if (key.slot >= layer.colorB.size()) {
            return false;
        }
        use(layer.colorB[key.slot]);
        return true;
    case LiveField::ClipOpacity:
    case LiveField::ClipSpeed:
    case LiveField::ClipLoop:
        if (key.slot >= layer.cells.size() || layer.cells[key.slot] < 0) {
            return false;
        }
        if (key.field == LiveField::ClipOpacity) {
            use(layer.clipOpacity[key.slot]);
        } else if (key.field == LiveField::ClipSpeed) {
            use(layer.playback[key.slot].speed);
        } else {
            use(layer.playback[key.slot].loop);
        }
        return true;
    case LiveField::ClipMove:
        return key.slot < layer.cells.size() && layer.cells[key.slot] >= 0 && useTransformPart(layer.clipTransform[key.slot], key.param, use);
    case LiveField::ClipValue:
        if (key.slot >= layer.cells.size() || layer.cells[key.slot] < 0 || key.param >= kClipValueCount) {
            return false;
        }
        use(layer.playback[key.slot].values[key.param]);
        return true;
    case LiveField::SceneLookPart:
        if (key.param >= sceneLayerControls().size()) {
            return false;
        }
        use(layer.sceneLook.*(sceneLayerControls()[key.param].value));
        return true;
    default:
        return useGrade(layer.grade, key.field, use) || useTransform(layer.transform, key.field, use) || useEffect(layer.fx, key, use);
    }
}

template <typename Part, typename Use>
bool useMaster(Part& master, const LiveKey& key, Use use) {
    switch (key.field) {
    case LiveField::Opacity:
        use(master.level);
        return true;
    case LiveField::Mix:
        use(master.mix);
        return true;
    default:
        return useGrade(master.grade, key.field, use) || useTransform(master.transform, key.field, use) || useEffect(master.fx, key, use);
    }
}

template <typename Part, typename Use>
bool useGroup(Part& group, const LiveKey& key, Use use) {
    switch (key.field) {
    case LiveField::Opacity:
        use(group.opacity);
        return true;
    case LiveField::Speed:
        use(group.speed);
        return true;
    case LiveField::Blend:
        use(group.blend);
        return true;
    case LiveField::Bypass:
        use(group.bypass);
        return true;
    case LiveField::Solo:
        use(group.solo);
        return true;
    case LiveField::Bus:
        use(group.bus);
        return true;
    default:
        return useTransform(group.transform, key.field, use) || useEffect(group.fx, key, use);
    }
}

struct Reader {
    double& out;
    template <typename Value>
    void operator()(const Value& value) const {
        out = static_cast<double>(value);
    }
};

struct Writer {
    double value;
    template <typename Value>
    void operator()(Value& target) const {
        if constexpr (std::is_same_v<Value, bool>) {
            target = value != 0.0;
        } else if constexpr (std::is_enum_v<Value>) {
            target = static_cast<Value>(static_cast<int>(value));
        } else {
            target = static_cast<Value>(value);
        }
    }
};

template <typename Part>
void add(const Part& part, const LiveKey& key, std::vector<LiveValue>& out) {
    double value = 0.0;
    if (liveValue(part, key, value)) {
        out.push_back({key, value});
    }
}

bool movesPicture(int effect) {
    const std::vector<EffectDef>& library = effectLibrary();
    return effect >= 0 && effect < static_cast<int>(library.size()) && library[static_cast<size_t>(effect)].transformKind != 0;
}

template <typename Part>
void addEffects(const Part& part, std::vector<LiveValue>& out) {
    for (size_t s = 0; s < part.fx.size(); ++s) {
        const EffectSlot& slot = part.fx[s];
        if (slot.effect < 0 || slot.loose) {
            continue;
        }
        const std::uint8_t index = static_cast<std::uint8_t>(s);
        add(part, {LiveField::EffectEnabled, index, 0}, out);
        add(part, {LiveField::EffectOpacity, index, 0}, out);
        for (size_t p = 0; p < slot.params.size(); ++p) {
            add(part, {LiveField::EffectParam, index, static_cast<std::uint8_t>(p)}, out);
        }
        if (movesPicture(slot.effect)) {
            for (std::uint8_t p = 0; p < kEffectMoveCount; ++p) {
                add(part, {LiveField::EffectMove, index, p}, out);
            }
        }
    }
}

template <typename Part, size_t Count>
void addFields(const Part& part, const LiveField (&fields)[Count], std::vector<LiveValue>& out) {
    for (const LiveField field : fields) {
        add(part, {field, 0, 0}, out);
    }
}

}

bool liveValue(const Layer& layer, const LiveKey& key, double& value) {
    return useLayer(layer, key, Reader{value});
}

bool liveValue(const Master& master, const LiveKey& key, double& value) {
    return useMaster(master, key, Reader{value});
}

bool liveValue(const LayerGroup& group, const LiveKey& key, double& value) {
    return useGroup(group, key, Reader{value});
}

bool setLiveValue(Layer& layer, const LiveKey& key, double value) {
    return useLayer(layer, key, Writer{value});
}

bool setLiveValue(Master& master, const LiveKey& key, double value) {
    return useMaster(master, key, Writer{value});
}

bool setLiveValue(LayerGroup& group, const LiveKey& key, double value) {
    return useGroup(group, key, Writer{value});
}

void readLiveValues(const Layer& layer, std::vector<LiveValue>& out) {
    addFields(layer, kLayerFields, out);
    addFields(layer, kGradeFields, out);
    addFields(layer, kTransformFields, out);
    for (std::uint8_t i = 0; i < 3; ++i) {
        add(layer, {LiveField::ColorA, i, 0}, out);
        add(layer, {LiveField::ColorB, i, 0}, out);
    }
    for (std::uint8_t i = 0; i < sceneLayerControls().size(); ++i) {
        add(layer, {LiveField::SceneLookPart, 0, i}, out);
    }
    for (int c = 0; c < kColumnCount; ++c) {
        if (layer.cells[static_cast<size_t>(c)] < 0) {
            continue;
        }
        const std::uint8_t column = static_cast<std::uint8_t>(c);
        add(layer, {LiveField::ClipOpacity, column, 0}, out);
        add(layer, {LiveField::ClipSpeed, column, 0}, out);
        add(layer, {LiveField::ClipLoop, column, 0}, out);
        for (std::uint8_t p = 0; p < std::size(kTransformFields); ++p) {
            add(layer, {LiveField::ClipMove, column, p}, out);
        }
        const std::array<float, kClipValueCount>& values = layer.playback[static_cast<size_t>(c)].values;
        for (std::uint8_t p = 0; p < values.size(); ++p) {
            out.push_back({{LiveField::ClipValue, column, p}, static_cast<double>(values[p])});
        }
    }
    addEffects(layer, out);
}

void readLiveValues(const Master& master, std::vector<LiveValue>& out) {
    const LiveField own[] = {LiveField::Opacity, LiveField::Mix};
    addFields(master, own, out);
    addFields(master, kGradeFields, out);
    addFields(master, kTransformFields, out);
    addEffects(master, out);
}

void readLiveValues(const LayerGroup& group, std::vector<LiveValue>& out) {
    addFields(group, kGroupFields, out);
    addFields(group, kTransformFields, out);
    addEffects(group, out);
}

}
