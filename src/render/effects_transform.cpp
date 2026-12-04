#include "render/effect_library_extra.hpp"

namespace nvj {

namespace {

const char* const kPassThrough = R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    return texture(uTex, uv);
}
)glsl";

}

void appendTransformEffects(std::vector<EffectDef>& fx) {
    fx.push_back({"Transform", {"Position X", "Position Y", "Scale", "Rotation"}, {0.5f, 0.5f, 0.5f, 0.5f}, kPassThrough, false, false});
    fx.back().transformKind = kTransformEffect;
    fx.push_back({"Slice Transform", {"Position X", "Position Y", "Scale", "Rotation"}, {0.5f, 0.5f, 0.5f, 0.5f}, kPassThrough, false, false});
    fx.back().transformKind = kSliceTransformEffect;
}

void appendSmoothTransformEffect(std::vector<EffectDef>& fx) {
    fx.push_back({"Smooth Transform", {"Glide", nullptr, nullptr, nullptr}, {0.5f, 0.5f, 0.5f, 0.5f}, kPassThrough, false, false});
    fx.back().transformKind = kSmoothTransformEffect;
}

}
