#include "render/effect_library_extra.hpp"

namespace nvj {

void appendTransformEffects(std::vector<EffectDef>& fx) {
    const char* const passThrough = R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    return texture(uTex, uv);
}
)glsl";
    fx.push_back({"Transform", {"Position X", "Position Y", "Scale", "Rotation"}, {0.5f, 0.5f, 0.5f, 0.5f}, passThrough, false, false});
    fx.back().transformKind = kTransformEffect;
    fx.push_back({"Slice Transform", {"Position X", "Position Y", "Scale", "Rotation"}, {0.5f, 0.5f, 0.5f, 0.5f}, passThrough, false, false});
    fx.back().transformKind = kSliceTransformEffect;
}

}
