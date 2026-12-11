#include "render/effect_library_extra.hpp"

namespace nvj {

namespace {

EffectDef wide(const char* name, std::array<const char*, kParamCount> names, std::array<float, kParamCount> defaults, const char* body) {
    EffectDef def;
    def.name = name;
    def.paramNames = names;
    def.defaults = defaults;
    for (size_t i = 0; i < defaults.size(); ++i) {
        if (names[i] == nullptr) {
            def.defaults[i] = 0.5f;
        }
    }
    def.body = body;
    return def;
}

}

void appendFootageEffects(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Neon Contour", {"Threshold", "Thickness", "Glow", "Hue", "Hue Speed", "Beat Flash", "Keep Image", "Saturation"}, {0.35f, 0.35f, 0.6f, 0.85f, 0.3f, 0.5f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = (0.5 + p.y * 3.0) / uRes;
    float l = luma(texture(uTex, uv).rgb);
    float gx = luma(texture(uTex, uv + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(texture(uTex, uv + vec2(0.0, px.y)).rgb) - luma(texture(uTex, uv - vec2(0.0, px.y)).rgb);
    float edge = ss(mix(0.004, 0.12, p.x), mix(0.03, 0.3, p.x), length(vec2(gx, gy)));
    float hue = p.w + uTime * (paramAt(4) - 0.5) * 0.4 + l * 0.3;
    vec3 neon = mix(vec3(luma(hc(hue))), hc(hue), paramAt(7));
    float flash = 1.0 + paramAt(5) * 2.0 * exp(-fract(uBeat) * 5.0);
    vec3 halo = vec3(0.0);
    for (int i = 1; i <= 4; ++i) {
        float r = float(i) * px.x * 3.0;
        halo += vec3(luma(texture(uTex, uv + vec2(r, 0.0)).rgb) - luma(texture(uTex, uv - vec2(r, 0.0)).rgb));
    }
    vec3 glow = neon * abs(halo.x) * 0.6 * p.z;
    vec3 base = texture(uTex, uv).rgb * paramAt(6);
    return vec4(base + neon * edge * flash * (0.6 + p.z) + glow, 1.0);
}
)glsl"));

    fx.push_back(wide("Glitch Riot", {"Amount", "Block Size", "Rate", "RGB Split", "Colour Flip", "Scan Lines", "Beat Burst", "Noise"}, {0.5f, 0.5f, 0.5f, 0.5f, 0.3f, 0.3f, 0.6f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float beat = exp(-fract(uBeat) * 6.0) * paramAt(6);
    float amount = clamp(p.x + beat + uKick * paramAt(6) * 0.5, 0.0, 1.5);
    float t = floor(uTime * mix(2.0, 30.0, p.z));
    vec2 blocks = mix(vec2(4.0, 3.0), vec2(48.0, 32.0), p.y);
    vec2 cell = floor(uv * blocks);
    float h = hash21(cell + t);
    float on = step(1.0 - amount * 0.6, h);
    vec2 shift = (vec2(hash21(cell * 1.3 + t), hash21(cell * 2.1 - t)) - 0.5) * 0.3 * on;
    vec2 q = uv + shift * vec2(1.0, 0.2);
    float split = p.w * 0.03 * (on + 0.2);
    vec3 c;
    c.r = texture(uTex, mrep(q + vec2(split, 0.0))).r;
    c.g = texture(uTex, mrep(q)).g;
    c.b = texture(uTex, mrep(q - vec2(split, 0.0))).b;
    float flip = step(1.0 - paramAt(4) * 0.3, hash21(cell + t * 1.7)) * on;
    c = mix(c, 1.0 - c.gbr, flip);
    float lines = step(0.5, fract(uv.y * uRes.y * 0.25)) * paramAt(5);
    c *= 1.0 - lines * 0.35;
    c += (hash21(uv * uRes + uTime) - 0.5) * paramAt(7) * 0.4;
    return vec4(c, 1.0);
}
)glsl"));

    fx.push_back(wide("Reactor Glow", {"Threshold", "Intensity", "Radius", "Warmth", "Kick Pulse", "Flicker"}, {0.55f, 0.6f, 0.5f, 0.7f, 0.5f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec3 base = texture(uTex, uv).rgb;
    vec3 sum = vec3(0.0);
    float radius = mix(0.002, 0.03, p.z);
    for (int i = 0; i < 16; ++i) {
        float a = float(i) * 2.39996;
        float r = sqrt(float(i) / 16.0) * radius;
        vec2 o = vec2(cos(a), sin(a)) * r * vec2(1.0 / uAspect, 1.0);
        vec3 s = texture(uTex, uv + o).rgb;
        sum += max(s - p.x, 0.0);
    }
    sum /= 16.0;
    vec3 tint = mix(vec3(0.3, 0.6, 1.0), vec3(1.0, 0.45, 0.1), p.w);
    float pulse = 1.0 + paramAt(4) * uKick * 2.0;
    float flicker = 1.0 - paramAt(5) * 0.5 * hash21(vec2(floor(uTime * 24.0), 3.0));
    return vec4(base + sum * tint * p.y * 6.0 * pulse * flicker, 1.0);
}
)glsl"));

    fx.push_back(wide("Voxelize", {"Size", "Depth", "Light Angle", "Edges", "Beat Push", "Colour Steps"}, {0.4f, 0.5f, 0.3f, 0.5f, 0.4f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float cells = mix(120.0, 12.0, p.x);
    vec2 grid = vec2(cells * uAspect, cells);
    vec2 id = floor(uv * grid);
    vec2 f = fract(uv * grid);
    vec3 c = texture(uTex, (id + 0.5) / grid).rgb;
    float h = luma(c) * p.y + paramAt(4) * exp(-fract(uBeat) * 4.0) * hash21(id + floor(uBeat));
    vec2 light = vec2(cos(p.z * 6.2831), sin(p.z * 6.2831));
    float bevel = clamp(dot(f - 0.5, light) * 2.0 * h, -1.0, 1.0);
    float edge = ss(0.0, 0.08, min(min(f.x, f.y), min(1.0 - f.x, 1.0 - f.y)));
    if (paramAt(5) > 0.01) {
        float steps = mix(16.0, 2.0, paramAt(5));
        c = floor(c * steps + 0.5) / steps;
    }
    c *= 0.7 + 0.9 * bevel + 0.3 * h;
    c *= mix(1.0, edge, p.w);
    return vec4(c, 1.0);
}
)glsl"));

    fx.push_back(wide("Hologram", {"Hue", "Scan Lines", "Flicker", "Jitter", "Edge Glow", "See-through", "Noise"}, {0.52f, 0.6f, 0.3f, 0.3f, 0.6f, 0.4f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float row = floor(uv.y * uRes.y / 3.0);
    float jitter = (hash21(vec2(row, floor(uTime * 20.0))) - 0.5) * 0.01 * p.w * step(0.9, hash21(vec2(floor(uTime * 6.0), row * 0.1)));
    vec2 q = uv + vec2(jitter, 0.0);
    vec3 src = texture(uTex, q).rgb;
    float l = luma(src);
    vec3 tint = hc(p.x);
    float scan = 0.65 + 0.35 * sin(uv.y * uRes.y * 0.7 - uTime * 8.0);
    scan = mix(1.0, scan, p.y);
    float flicker = 1.0 - p.z * 0.4 * hash21(vec2(floor(uTime * 15.0), 1.0));
    vec2 px = 1.5 / uRes;
    float edge = abs(luma(texture(uTex, q + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, q - vec2(px.x, 0.0)).rgb)) + abs(luma(texture(uTex, q + vec2(0.0, px.y)).rgb) - luma(texture(uTex, q - vec2(0.0, px.y)).rgb));
    vec3 c = tint * (l * 1.3 + edge * paramAt(4) * 4.0) * scan * flicker;
    c += (hash21(uv * uRes + uTime) - 0.5) * paramAt(6) * 0.3;
    float alpha = mix(1.0, clamp(l * 1.5 + edge, 0.0, 1.0), paramAt(5));
    return vec4(c * alpha, 1.0);
}
)glsl"));

    fx.push_back(wide("Square Tunnel Map", {"Depth", "Speed", "Rotation", "Sides", "Fog", "Beat Jump"}, {0.5f, 0.5f, 0.5f, 0.0f, 0.5f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    c = rot((p.z - 0.5) * uTime * 0.8) * c;
    float sides = floor(mix(4.0, 9.0, paramAt(3)));
    float a = atan(c.y, c.x);
    float seg = 6.2831 / sides;
    float r = length(c) * cos(seg * 0.5) / cos(mod(a, seg) - seg * 0.5);
    float z = mix(0.1, 0.6, p.x) / max(r, 0.001);
    float jump = floor(uBeat) * paramAt(5) * 0.5;
    vec2 q = vec2(a / 6.2831 + 0.5, fract(z + uTime * (p.y - 0.5) * 2.0 + jump));
    vec3 col = texture(uTex, mrep(q * vec2(2.0, 1.0))).rgb;
    col *= mix(1.0, ss(0.0, 0.5, r), paramAt(4));
    return vec4(col, 1.0);
}
)glsl"));

    fx.push_back(wide("Laser Grid", {"Density", "Speed", "Hue", "Width", "Horizon", "Glow", "Beat Flash"}, {0.5f, 0.5f, 0.85f, 0.3f, 0.45f, 0.6f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec3 base = texture(uTex, uv).rgb;
    float horizon = mix(0.2, 0.7, paramAt(4));
    float below = horizon - uv.y;
    vec3 col = base;
    if (below > 0.0) {
        float depth = 0.3 / below;
        vec2 g = vec2((uv.x - 0.5) * depth * mix(2.0, 12.0, p.x), depth * mix(1.0, 6.0, p.x) + uTime * (p.y - 0.2) * 4.0);
        vec2 d = abs(fract(g) - 0.5);
        float width = mix(0.01, 0.08, p.w) * depth * 0.3;
        float line = ss(width, 0.0, min(d.x, d.y));
        float fade = ss(0.0, 0.25, below);
        float flash = 1.0 + paramAt(6) * 2.0 * exp(-fract(uBeat) * 5.0);
        col += hc(p.z) * line * fade * flash * (0.6 + paramAt(5));
    }
    col += hc(p.z) * exp(-abs(below) * 40.0) * paramAt(5) * 0.6;
    return vec4(col, 1.0);
}
)glsl"));

    fx.push_back(wide("Light Sweep", {"Angle", "Speed", "Width", "Intensity", "Hue", "Beat Sync"}, {0.15f, 0.5f, 0.3f, 0.6f, 0.08f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec3 base = texture(uTex, uv).rgb;
    vec2 dir = vec2(cos(p.x * 3.1416), sin(p.x * 3.1416));
    float phase = paramAt(5) > 0.5 ? fract(uBeat * 0.5) : fract(uTime * mix(0.05, 0.8, p.y));
    float along = dot((uv - 0.5) * vec2(uAspect, 1.0), dir) / (uAspect * 0.5 + 0.5) + 0.5;
    float band = exp(-pow((along - mix(-0.3, 1.3, phase)) / mix(0.02, 0.3, p.z), 2.0));
    vec3 light = mix(vec3(1.0), hc(paramAt(4)), 0.6);
    return vec4(base + light * band * p.w * (0.5 + luma(base)), 1.0);
}
)glsl"));

    fx.push_back(wide("Sci-Fi HUD", {"Size", "Hue", "Rings", "Ticks", "Data Bars", "Crosshair", "Spin", "Opacity"}, {0.5f, 0.52f, 0.7f, 0.5f, 0.6f, 0.5f, 0.4f, 0.8f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec3 base = texture(uTex, uv).rgb;
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) / mix(0.4, 1.2, p.x);
    float r = length(c);
    float a = atan(c.y, c.x);
    vec3 tint = hc(p.y);
    float hud = 0.0;
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float rr = 0.2 + fi * 0.09;
        float spin = uTime * (paramAt(6) - 0.5) * (fi + 1.0) * (mod(fi, 2.0) * 2.0 - 1.0);
        float arc = step(0.35, fract((a + spin) / 6.2831 * (2.0 + fi)));
        hud += ss(0.006, 0.0, abs(r - rr)) * arc * p.z;
    }
    float ticks = step(0.8, fract(a / 6.2831 * 72.0)) * step(abs(r - 0.48), 0.02) * p.w;
    hud += ticks;
    float bars = 0.0;
    if (abs(c.y + 0.42) < 0.06 && abs(c.x) < 0.4) {
        float x = (c.x + 0.4) / 0.8;
        float h = spec(x);
        bars = step(c.y + 0.48, h * 0.12) * step(0.3, fract(x * 32.0)) * paramAt(4);
    }
    hud += bars;
    float aim = (ss(0.003, 0.0, abs(c.x)) * step(abs(c.y), 0.08) * step(0.02, abs(c.y)) + ss(0.003, 0.0, abs(c.y)) * step(abs(c.x), 0.08) * step(0.02, abs(c.x))) * paramAt(5);
    hud += aim;
    hud *= 1.0 + 0.6 * exp(-fract(uBeat) * 5.0);
    return vec4(base + tint * clamp(hud, 0.0, 1.5) * paramAt(7), 1.0);
}
)glsl"));

    fx.push_back(wide("Prism Shards", {"Shards", "Offset", "Rotation", "Rainbow", "Beat Shuffle", "Mix"}, {0.4f, 0.4f, 0.3f, 0.5f, 0.5f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float count = floor(mix(3.0, 14.0, p.x));
    float a = atan(c.y, c.x);
    float id = floor((a + 3.1416) / 6.2831 * count);
    float shuffle = floor(uBeat) * paramAt(4);
    float h = hash21(vec2(id, shuffle));
    vec2 shift = vec2(cos(h * 6.2831), sin(h * 6.2831)) * p.y * 0.08;
    vec2 q = rot((h - 0.5) * p.z) * c + shift;
    vec2 tuv = q / vec2(uAspect, 1.0) + 0.5;
    vec3 col;
    col.r = texture(uTex, mrep(tuv + shift * p.w * 0.3)).r;
    col.g = texture(uTex, mrep(tuv)).g;
    col.b = texture(uTex, mrep(tuv - shift * p.w * 0.3)).b;
    col *= 0.85 + 0.3 * h;
    float seam = ss(0.02, 0.0, abs(fract((a + 3.1416) / 6.2831 * count) - 0.5) - 0.48);
    col += hc(h + uTime * 0.1) * seam * 0.5 * p.w;
    return vec4(mix(texture(uTex, uv).rgb, col, paramAt(5)), 1.0);
}
)glsl"));
}

}
