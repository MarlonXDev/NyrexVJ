#include "render/effect_library_extra.hpp"

namespace nvj {

namespace {

EffectDef wide(const char* name, std::array<const char*, kParamCount> names, std::array<float, kParamCount> defaults, const char* body, bool is3d) {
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
    def.is3d = is3d;
    return def;
}

}

void appendCrazyEffectsD(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Torus Screen 3D", {"Size", "Speed", "Tilt", "Repeat", "Glow", "Backdrop"}, {0.5f, 0.4f, 0.5f, 0.3f, 0.4f, 0.15f}, R"glsl(
float torusD(vec3 p, vec2 t) {
    return length(vec2(length(p.xz) - t.x, p.y)) - t.y;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    vec3 ro = vec3(0.0, 0.0, -2.4);
    vec3 rd = normalize(vec3(sp, 1.3));
    mat2 rx = rot(mix(0.3, 1.4, p.z));
    mat2 ry = rot(uTime * mix(0.0, 1.0, p.y));
    ro.yz = rx * ro.yz;
    rd.yz = rx * rd.yz;
    vec2 tor = vec2(mix(0.5, 0.9, p.x), mix(0.15, 0.35, p.x));
    float d = 0.0;
    bool hit = false;
    for (int i = 0; i < 64; ++i) {
        vec3 q = ro + rd * d;
        q.xz = ry * q.xz;
        float s = torusD(q, tor);
        if (s < 0.001) {
            hit = true;
            break;
        }
        d += s;
        if (d > 6.0) {
            break;
        }
    }
    vec3 col = texture(uTex, uv).rgb * paramAt(5);
    if (hit) {
        vec3 q = ro + rd * d;
        q.xz = ry * q.xz;
        float u = atan(q.z, q.x) / 6.28318 + 0.5;
        vec2 cq = vec2(length(q.xz) - tor.x, q.y);
        float v = atan(cq.y, cq.x) / 6.28318 + 0.5;
        float rep = floor(mix(1.0, 4.0, p.w));
        vec2 suv = vec2(fract(u * rep), fract(v + 0.25));
        vec3 img = texture(uTex, suv).rgb;
        vec3 n = normalize(vec3(q.x - normalize(q.xz).x * tor.x * (q.x / max(length(q.xz), 1e-4)) * 0.0, 0.0, 0.0) + vec3(normalize(q.xz) * cq.x, cq.y).xzy * vec3(1.0, 1.0, 1.0));
        float shade = 0.45 + 0.55 * clamp(0.5 + 0.5 * cq.y / tor.y, 0.0, 1.0);
        float rim = pow(1.0 - abs(dot(normalize(vec3(cq.x * normalize(q.xz).x, cq.y, cq.x * normalize(q.xz).y)), rd)), 3.0);
        col = img * shade + hc(0.55) * rim * paramAt(4);
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Twisted Pillar 3D", {"Twist", "Speed", "Width", "Glow", "Backdrop"}, {0.5f, 0.4f, 0.5f, 0.4f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float w = mix(0.15, 0.45, p.z);
    float ang = sp.y * mix(0.0, 6.0, p.x) + uTime * mix(0.0, 2.0, p.y);
    vec3 col = texture(uTex, uv).rgb * paramAt(4);
    float best = -1.0;
    for (int f = 0; f < 4; ++f) {
        float fa = ang + float(f) * 1.5708;
        float c0 = cos(fa);
        float c1 = cos(fa + 1.5708);
        float x0 = sin(fa) * w;
        float x1 = sin(fa + 1.5708) * w;
        if (c0 > 0.0 || c1 > 0.0) {
        }
        float lo = min(x0, x1);
        float hi = max(x0, x1);
        float facing = (c0 + c1) * 0.5;
        if (sp.x >= lo && sp.x <= hi && facing > 0.0 && facing > best) {
            float u = (sp.x - x0) / (x1 - x0);
            vec2 suv = vec2(u, uv.y);
            vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
            float edge = ss(0.04, 0.0, min(u, 1.0 - u));
            col = img * (0.35 + 0.65 * facing) + hc(0.6 + float(f) * 0.1) * edge * paramAt(3) * 1.5;
            best = facing;
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Shattered Pane", {"Cells", "Offset", "Edge Glow", "Colour shift", "Beat Kick"}, {0.4f, 0.4f, 0.5f, 0.3f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    vec2 impact = vec2(0.1, 0.05);
    vec2 d = q - impact;
    float r = length(d);
    float a = atan(d.y, d.x);
    float n = mix(6.0, 20.0, p.x);
    float sector = floor(a / 6.28318 * n);
    float ringIdx = floor(log(r * 8.0 + 1.0) * 3.0);
    vec2 cell = vec2(sector, ringIdx);
    float h = hash21(cell);
    float kick = paramAt(4) * exp(-fract(uBeat) * 4.0);
    vec2 offs = (vec2(hash21(cell + 1.0), hash21(cell + 2.0)) - 0.5) * mix(0.0, 0.05, p.y) * (1.0 + kick * 3.0);
    vec2 suv = uv + offs;
    vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
    img = mix(img, img.gbr, step(0.85, h) * p.w);
    float sa = fract(a / 6.28318 * n);
    float sr = fract(log(r * 8.0 + 1.0) * 3.0);
    float crack = ss(0.04, 0.0, min(sa, 1.0 - sa) * r * 6.0) + ss(0.05, 0.0, min(sr, 1.0 - sr)) * step(0.4, h);
    vec3 col = img * (0.85 + 0.3 * h) + vec3(0.9, 0.95, 1.0) * crack * p.z * 1.2;
    col += vec3(1.0) * exp(-r * 40.0) * p.z;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Layer Dive 3D", {"Layers", "Speed", "Spread", "Fade out", "Spin", "Beat Push"}, {0.5f, 0.4f, 0.5f, 0.5f, 0.2f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    int layers = int(mix(3.0, 10.0, p.x));
    vec3 col = vec3(0.0);
    float push = paramAt(5) * exp(-fract(uBeat) * 4.0);
    for (int i = 9; i >= 0; --i) {
        if (i >= layers) {
            continue;
        }
        float fi = float(i);
        float z = fract(fi / float(layers) - uTime * mix(0.0, 0.4, p.y)) * 4.0 + 0.3 - push * 0.3;
        vec2 off = (vec2(hash21(vec2(fi, floor(uTime * 0.0))), hash21(vec2(fi, 2.0))) - 0.5) * mix(0.0, 1.2, p.z);
        vec2 q = sp * z - off;
        q *= rot(fi * paramAt(4) * 0.8);
        vec2 suv = q / vec2(uAspect, 1.0) + 0.5;
        if (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0) {
            vec3 img = texture(uTex, suv).rgb;
            float fade = exp(-z * mix(0.0, 0.8, p.w));
            float alpha = ss(0.05, 0.15, luma(img)) * 0.5 + 0.5;
            vec2 e = min(suv, 1.0 - suv);
            float border = ss(0.01, 0.0, min(e.x, e.y));
            col = mix(col, img * fade + hc(0.6 + fi * 0.08) * border * fade, alpha);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Kick Shockwave", {"Strength", "Width", "Speed", "Colour Split", "Center X", "Center Y"}, {0.5f, 0.4f, 0.5f, 0.4f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = vec2(paramAt(4), paramAt(5));
    vec2 d = (uv - c) * vec2(uAspect, 1.0);
    float r = length(d);
    float age = fract(uBeat);
    float front = age * mix(0.6, 2.0, p.z);
    float w = mix(0.03, 0.2, p.y);
    float wave = exp(-pow((r - front) / w, 2.0)) * (1.0 - age) * p.x;
    vec2 dir = d / max(r, 1e-4) / vec2(uAspect, 1.0);
    float split = p.w * 0.02 * wave;
    vec3 col;
    col.r = texture(uTex, clamp(uv - dir * (wave * 0.06 + split), 0.0, 1.0)).r;
    col.g = texture(uTex, clamp(uv - dir * wave * 0.06, 0.0, 1.0)).g;
    col.b = texture(uTex, clamp(uv - dir * (wave * 0.06 - split), 0.0, 1.0)).b;
    col += vec3(1.0) * wave * 0.25;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Echo Zoom Burst", {"Echoes", "Zoom", "Decay", "Spin", "Hue Shift", "Beat Kick"}, {0.5f, 0.4f, 0.5f, 0.2f, 0.3f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    int n = int(mix(2.0, 10.0, p.x));
    float kick = mix(1.0, 0.3, paramAt(5)) + paramAt(5) * exp(-fract(uBeat) * 4.0);
    vec3 col = texture(uTex, uv).rgb;
    float wsum = 1.0;
    for (int i = 1; i < 10; ++i) {
        if (i >= n) {
            break;
        }
        float fi = float(i);
        float s = 1.0 + fi * mix(0.02, 0.15, p.y) * kick;
        vec2 q = (uv - 0.5) / s;
        q *= rot(fi * (p.z * 0.0 + paramAt(3)) * 0.1);
        vec3 img = texture(uTex, clamp(q + 0.5, 0.0, 1.0)).rgb;
        float w = pow(mix(0.3, 0.9, p.z), fi);
        img = mix(img, img.gbr, paramAt(4) * fract(fi * 0.37));
        col = max(col, img * w * 1.2);
        wsum += w;
    }
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Sphere Dots 3D", {"Size", "Light Angle", "Shine", "Gap", "Beat Pulse"}, {0.68f, 0.3f, 0.5f, 0.2f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float size = mix(90.0, 14.0, p.x);
    vec2 grid = vec2(size * uAspect, size);
    vec2 cell = floor(uv * grid);
    vec2 local = fract(uv * grid) - 0.5;
    vec3 img = texture(uTex, (cell + 0.5) / grid).rgb;
    float pulse = 1.0 + paramAt(4) * 0.3 * exp(-fract(uBeat) * 5.0);
    float r = mix(0.2, 0.5, sqrt(luma(img))) * (1.0 - paramAt(3) * 0.4) * pulse;
    float d = length(local) / r;
    vec3 col = vec3(0.0);
    if (d < 1.0) {
        vec3 n = vec3(local / r, sqrt(1.0 - d * d));
        float la = p.y * 6.28318;
        vec3 l = normalize(vec3(cos(la), sin(la), 1.2));
        float dif = clamp(dot(n, l), 0.0, 1.0);
        float sp = pow(clamp(dot(reflect(-l, n), vec3(0.0, 0.0, 1.0)), 0.0, 1.0), 30.0);
        col = img * (0.25 + dif * 0.95) + vec3(sp) * p.z;
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Water Mirror 3D", {"Horizon", "Ripple", "Speed", "Reflection", "Tint"}, {0.45f, 0.4f, 0.4f, 0.7f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float h = mix(0.15, 0.7, p.x);
    vec3 col;
    if (uv.y > h) {
        vec2 suv = vec2(uv.x, h + (uv.y - h) * (1.0 - h) / max(1.0 - h, 1e-3));
        col = texture(uTex, vec2(uv.x, (uv.y - h) / (1.0 - h))).rgb;
    } else {
        float depth = (h - uv.y) / h;
        float persp = 1.0 / (depth + 0.05);
        float t = uTime * mix(0.2, 3.0, p.z);
        float wave = sin(uv.x * 40.0 * (1.0 + depth) + persp * 2.0 - t * 3.0) * 0.5 + sin(uv.x * 23.0 - persp * 3.0 + t * 2.0) * 0.5;
        float amp = p.y * 0.02 * (0.3 + depth);
        float ry = 1.0 - depth;
        vec2 ruv = vec2(uv.x + wave * amp, clamp(ry + wave * amp * 2.0, 0.0, 1.0));
        vec3 refl = texture(uTex, ruv).rgb;
        vec3 water = mix(vec3(0.0), hc(p.w) * 0.15, 0.5);
        float fres = mix(0.3, 1.0, pow(1.0 - depth, 2.0));
        col = mix(water, refl, paramAt(3) * fres);
        float glint = pow(max(wave, 0.0), 12.0) * (1.0 - depth) * 0.4;
        col += vec3(glint);
    }
    return vec4(col, 1.0);
}
)glsl", true));
}

}
