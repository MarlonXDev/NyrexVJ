#include "render/effect_library_extra.hpp"

#include "core/transform_control.hpp"

#include <utility>

namespace nvj {

namespace {

const char* const kPassThrough = R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    return texture(uTex, uv);
}
)glsl";

}

void appendTransformEffect(std::vector<EffectDef>& fx, const char* name, int kind) {
    EffectDef def;
    def.name = name;
    def.paramNames.fill(nullptr);
    def.defaults.fill(0.5f);
    def.body = kPassThrough;
    def.transformKind = kind;
    for (int p = 0; p < kParamCount; ++p) {
        const int part = transformEffectPart(kind, p);
        if (part >= 0) {
            def.paramNames[static_cast<size_t>(p)] = transformPartLabel(static_cast<TransformPart>(part));
        }
    }
    if (kind == kSmoothTransformEffect) {
        def.paramNames[0] = "Glide";
    }
    fx.push_back(std::move(def));
}

void appendTransformEffects(std::vector<EffectDef>& fx) {
    appendTransformEffect(fx, "Transform", kTransformEffect);
    appendTransformEffect(fx, "Slice Transform", kSliceTransformEffect);
}

void appendSmoothTransformEffect(std::vector<EffectDef>& fx) {
    appendTransformEffect(fx, "Smooth Transform", kSmoothTransformEffect);
}

}
