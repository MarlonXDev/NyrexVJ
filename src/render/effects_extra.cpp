#include "render/effect_library_extra.hpp"

namespace nvj {

void appendExtraEffects(std::vector<EffectDef>& fx) {
    fx.push_back({"Radial Blur", {"Amount", "Center X", "Center Y", "Beat Pulse"}, {0.45f, 0.5f, 0.5f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = vec2(p.y, p.z);
    vec2 d = uv - c;
    float amt = p.x * 0.35 * (1.0 + p.w * 2.0 * exp(-fract(uBeat) * 5.0));
    vec4 acc = vec4(0.0);
    float w = 0.0;
    for (int i = 0; i < 20; ++i) {
        float t = float(i) / 19.0;
        float wt = 1.0 - t * 0.6;
        acc += texture(uTex, c + d * (1.0 - amt * t)) * wt;
        w += wt;
    }
    return vec4(acc.rgb / w, acc.a / w);
}
)glsl", false, false});

    fx.push_back({"Light Rays", {"Intensity", "Length", "Threshold", "Decay"}, {0.5f, 0.6f, 0.45f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 base = texture(uTex, uv);
    vec2 d = (vec2(0.5) - uv) * mix(0.1, 0.9, p.y) / 28.0;
    vec2 q = uv;
    float decay = mix(0.9, 0.99, p.w);
    float w = 1.0;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 28; ++i) {
        q += d;
        acc += max(texture(uTex, q).rgb - p.z, 0.0) * w;
        w *= decay;
    }
    return vec4(base.rgb + acc * p.x * 0.35, base.a);
}
)glsl", false, false});

    fx.push_back({"Chromatic Aberration", {"Amount", "Falloff", "Beat Pulse", nullptr}, {0.4f, 0.6f, 0.3f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = uv - 0.5;
    float r = length(c * vec2(uAspect, 1.0));
    float amt = p.x * 0.08 * mix(1.0, r * 2.0, p.y) * (1.0 + p.z * 3.0 * exp(-fract(uBeat) * 5.0));
    vec2 d = c * amt;
    return vec4(texture(uTex, uv + d).r, texture(uTex, uv).g, texture(uTex, uv - d).b, 1.0);
}
)glsl", false, false});

    fx.push_back({"VHS", {"Distortion", "Noise", "Bleed", "Tracking"}, {0.5f, 0.4f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float t = uTime;
    float band = sin(uv.y * 3.0 + t * 0.7) * sin(uv.y * 17.0 - t * 2.3);
    float jit = (hash21(vec2(floor(uv.y * 240.0), floor(t * 30.0))) - 0.5) * 0.004 * p.x;
    float track = ss(0.96, 1.0, sin(uv.y * 1.5 - t * mix(0.2, 1.8, p.w)) * 0.5 + 0.5);
    float sh = band * 0.004 * p.x + jit + track * 0.06 * p.x;
    vec2 q = vec2(uv.x + sh, uv.y);
    float bleed = p.z * 0.012;
    vec3 c;
    vec4 sr = texture(uTex, vec2(q.x + bleed, q.y));
    vec4 sg = texture(uTex, q);
    vec4 sb = texture(uTex, vec2(q.x - bleed, q.y));
    c.r = sr.r;
    c.g = sg.g;
    c.b = sb.b;
    float n = hash21(uv * uRes + t);
    c = mix(c, vec3(n), p.y * 0.25 * (0.4 + track));
    float l = luma(c);
    c = mix(vec3(l), c, 0.8);
    c *= 0.9 + 0.1 * sin(uv.y * uRes.y * 1.5);
    return vec4(c, max(sg.a, max(sr.a, sb.a)));
}
)glsl", false, false});

    fx.push_back({"CRT", {"Curvature", "Mask", "Scanlines", "Flicker"}, {0.5f, 0.5f, 0.5f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = uv * 2.0 - 1.0;
    c *= 1.0 + p.x * 0.25 * dot(c, c);
    vec2 q = c * 0.5 + 0.5;
    float inside = step(0.0, q.x) * step(q.x, 1.0) * step(0.0, q.y) * step(q.y, 1.0);
    vec3 col = texture(uTex, clamp(q, 0.0, 1.0)).rgb;
    float m = mod(floor(q.x * uRes.x), 3.0);
    vec3 mask = vec3(m < 1.0 ? 1.0 : 0.55, (m >= 1.0 && m < 2.0) ? 1.0 : 0.55, m >= 2.0 ? 1.0 : 0.55);
    col *= mix(vec3(1.0), mask * 1.25, p.y);
    float sl = 0.5 + 0.5 * sin(q.y * uRes.y * PI);
    col *= 1.0 - p.z * 0.6 * (1.0 - sl);
    col *= 1.0 - p.w * 0.12 * (0.5 + 0.5 * sin(uTime * 60.0));
    float vig = 1.0 - 0.35 * dot(c, c) * p.x;
    return vec4(col * vig * inside, 1.0);
}
)glsl", false, false});

    fx.push_back({"Halftone", {"Size", "Angle", "Softness", "Color"}, {0.45f, 0.25f, 0.3f, 0.7f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = mix(160.0, 30.0, p.x);
    float a = p.y * PI;
    vec2 g = rot(a) * ((uv - 0.5) * vec2(uAspect, 1.0)) * n;
    vec2 cell = floor(g) + 0.5;
    vec2 cuv = rot(-a) * (cell / n) / vec2(uAspect, 1.0) + 0.5;
    vec3 col = texture(uTex, clamp(cuv, 0.0, 1.0)).rgb;
    float l = luma(col);
    float d = length(fract(g) - 0.5);
    float rad = sqrt(l) * 0.72;
    float soft = mix(0.02, 0.25, p.z);
    float m = 1.0 - ss(rad - soft, rad + soft * 0.2 + 0.001, d);
    vec3 dotc = mix(vec3(1.0), clamp(col / max(l, 0.08), 0.0, 1.5), p.w);
    return vec4(dotc * m, 1.0);
}
)glsl", false, false});

    fx.push_back({"Hex Mosaic", {"Size", "Gap", "Beat Pulse", nullptr}, {0.45f, 0.3f, 0.3f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = mix(60.0, 8.0, p.x) * (1.0 - p.z * 0.3 * exp(-fract(uBeat) * 4.0));
    vec2 g = (uv - 0.5) * vec2(uAspect, 1.0) * n;
    vec2 s = vec2(1.0, 1.7320508);
    vec2 a = mod(g, s) - s * 0.5;
    vec2 b = mod(g - s * 0.5, s) - s * 0.5;
    vec2 gv = dot(a, a) < dot(b, b) ? a : b;
    vec2 center = g - gv;
    vec2 q = center / n / vec2(uAspect, 1.0) + 0.5;
    vec2 ag = abs(gv);
    float hd = max(dot(ag, normalize(vec2(1.0, 1.7320508))), ag.x);
    float edge = 0.5 - p.y * 0.3;
    float m = 1.0 - ss(edge - 0.03, edge, hd);
    return vec4(texture(uTex, clamp(q, 0.0, 1.0)).rgb * m, 1.0);
}
)glsl", false, false});

    fx.push_back({"Slice Shift", {"Slices", "Amount", "Speed", "Direction"}, {0.4f, 0.5f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(3.0, 40.0, p.x) + 0.5);
    bool horiz = p.w < 0.5;
    float coord = horiz ? uv.y : uv.x;
    float id = floor(coord * n);
    float rate = mix(0.5, 4.0, p.z);
    float t = floor(uBeat * rate);
    float f = fract(uBeat * rate);
    float h = hash21(vec2(id, t)) - 0.5;
    float h2 = hash21(vec2(id, t + 1.0)) - 0.5;
    float off = mix(h, h2, ss(0.6, 1.0, f)) * p.y * 0.8;
    vec2 q = horiz ? vec2(uv.x + off, uv.y) : vec2(uv.x, uv.y + off);
    return texture(uTex, mrep(q));
}
)glsl", false, false});

    fx.push_back({"Shockwave", {"Strength", "Width", "Speed", "Beat Sync"}, {0.6f, 0.4f, 0.4f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(c);
    float ph = p.w > 0.5 ? fract(uBeat * 0.5) : fract(uTime * mix(0.1, 1.0, p.z));
    float radius = ph * 1.4;
    float w = mix(0.03, 0.25, p.y);
    float d = r - radius;
    float k = exp(-d * d / (w * w)) * (1.0 - ph);
    vec2 dir = c / max(r, 0.0001);
    vec2 q = c - dir * k * p.x * 0.2;
    vec4 s4 = texture(uTex, clamp(q / vec2(uAspect, 1.0) + 0.5, 0.0, 1.0));
    vec3 col = s4.rgb;
    col += k * p.x * 0.15;
    return vec4(col, s4.a);
}
)glsl", false, false});

    fx.push_back({"Ripple", {"Amount", "Frequency", "Speed", "Decay"}, {0.5f, 0.4f, 0.4f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(c);
    float f = mix(6.0, 60.0, p.y);
    float wv = sin(r * f - uTime * mix(0.0, 8.0, p.z));
    float amp = p.x * 0.03 * exp(-r * mix(0.0, 4.0, p.w)) * (1.0 + uKick);
    vec2 dir = c / max(r, 0.0001);
    vec2 q = c + dir * wv * amp;
    return texture(uTex, mrep(q / vec2(uAspect, 1.0) + 0.5));
}
)glsl", false, false});

    fx.push_back({"Polar Coordinates", {"Mix", "Zoom", "Rotation", "Repeat"}, {1.0f, 0.5f, 0.0f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(c) * 2.0;
    float a = atan(c.y, c.x) / (2.0 * PI) + 0.5 + p.z;
    float rep = floor(mix(1.0, 6.0, p.w) + 0.5);
    vec2 polar = vec2(a * rep * 2.0, r * pow(2.0, mix(-1.0, 1.0, p.y)));
    return texture(uTex, mix(uv, mrep(polar), p.x));
}
)glsl", false, false});

    fx.push_back({"Infinite Zoom", {"Speed", "Layers", "Rotate", "Overlap"}, {0.5f, 0.6f, 0.5f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float t = uTime * mix(0.0, 0.6, p.x);
    float spin = (p.z - 0.5) * 0.6;
    int n = int(mix(2.0, 5.0, p.y) + 0.5);
    vec4 acc = vec4(0.0);
    float wsum = 0.0;
    for (int i = 0; i < 5; ++i) {
        if (i >= n) break;
        float ph = fract(t + float(i) / float(n));
        float s = pow(2.0, ph * 3.0);
        vec2 q = rot(spin * ph * 3.0) * c / s;
        float w = pow(sin(ph * PI), mix(0.5, 3.0, p.w));
        acc += texture(uTex, mrep(q / vec2(uAspect, 1.0) + 0.5)) * w;
        wsum += w;
    }
    return vec4(acc.rgb / max(wsum, 0.001), acc.a / max(wsum, 0.001));
}
)glsl", false, false});

    fx.push_back({"Flow Displace", {"Amount", "Scale", "Speed", "Detail"}, {0.5f, 0.4f, 0.4f, 0.5f}, R"glsl(
float fbm2(vec2 p, float detail) {
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        float on = float(i) < mix(1.0, 4.0, detail) ? 1.0 : 0.0;
        s += vn(p) * a * on;
        p = p * 2.03 + 11.7;
        a *= 0.5;
    }
    return s;
}

vec4 effect(vec2 uv, vec4 p) {
    float sc = mix(1.5, 8.0, p.y);
    float t = uTime * p.z;
    vec2 q = uv * sc * vec2(uAspect, 1.0);
    vec2 d = vec2(fbm2(q + vec2(t, 0.0), p.w) - 0.45, fbm2(q.yx + vec2(5.2, -t), p.w) - 0.45);
    return texture(uTex, mrep(uv + d * p.x * 0.3));
}
)glsl", false, false});

    fx.push_back({"Duotone", {"Shadows", "Highlights", "Contrast", "Mix"}, {0.75f, 0.12f, 0.6f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float lo = mix(0.0, 0.35, p.z);
    float l = smoothstep(lo, 1.0 - lo, luma(c.rgb));
    vec3 col = mix(hc(p.x) * 0.3, hc(p.y), l);
    return vec4(mix(c.rgb, col, p.w), c.a);
}
)glsl", false, false});

    fx.push_back({"Solarize", {"Threshold", "Mix", "Hue Shift", nullptr}, {0.5f, 1.0f, 0.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 s = mix(c.rgb, 1.0 - c.rgb, step(vec3(p.x), c.rgb));
    s = hueShift(s, p.z * 0.5);
    return vec4(mix(c.rgb, s, p.y), c.a);
}
)glsl", false, false});

    fx.push_back({"Neon Edge", {"Strength", "Glow", "Hue", "Rainbow"}, {0.5f, 0.5f, 0.55f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = mix(1.0, 3.0, p.y) / uRes;
    float tl = luma(texture(uTex, uv + px * vec2(-1.0, -1.0)).rgb);
    float t = luma(texture(uTex, uv + px * vec2(0.0, -1.0)).rgb);
    float tr = luma(texture(uTex, uv + px * vec2(1.0, -1.0)).rgb);
    float l = luma(texture(uTex, uv + px * vec2(-1.0, 0.0)).rgb);
    float r = luma(texture(uTex, uv + px * vec2(1.0, 0.0)).rgb);
    float bl = luma(texture(uTex, uv + px * vec2(-1.0, 1.0)).rgb);
    float b = luma(texture(uTex, uv + px * vec2(0.0, 1.0)).rgb);
    float br = luma(texture(uTex, uv + px * vec2(1.0, 1.0)).rgb);
    float gx = -tl - 2.0 * l - bl + tr + 2.0 * r + br;
    float gy = -tl - 2.0 * t - tr + bl + 2.0 * b + br;
    float e = clamp(length(vec2(gx, gy)) * mix(2.0, 20.0, p.x), 0.0, 1.0);
    vec3 fixedCol = hc(p.z);
    vec3 moving = hc(luma(texture(uTex, uv).rgb) * 1.5 + uTime * 0.1 + p.z);
    vec3 neon = mix(fixedCol, moving, p.w);
    vec3 base = texture(uTex, uv).rgb * 0.15;
    return vec4(base + neon * e * (1.0 + p.y * 1.5), 1.0);
}
)glsl", false, false});

    fx.push_back({"Sharpen", {"Amount", "Radius", nullptr, nullptr}, {0.5f, 0.4f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = mix(0.7, 2.5, p.y) / uRes;
    vec4 c = texture(uTex, uv);
    vec3 blur = (texture(uTex, uv + vec2(px.x, 0.0)).rgb + texture(uTex, uv - vec2(px.x, 0.0)).rgb + texture(uTex, uv + vec2(0.0, px.y)).rgb + texture(uTex, uv - vec2(0.0, px.y)).rgb) * 0.25;
    return vec4(max(c.rgb + (c.rgb - blur) * p.x * 4.0, 0.0), c.a);
}
)glsl", false, false});

    fx.push_back({"Camera Shake", {"Amount", "Speed", "Beat Kick", "Roll"}, {0.4f, 0.5f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float t = uTime * mix(4.0, 30.0, p.y);
    vec2 o = vec2(sin(t * 1.3) + sin(t * 2.7 + 1.0), sin(t * 1.7 + 2.0) + sin(t * 3.1)) * 0.005 * p.x;
    float kick = exp(-fract(uBeat) * 8.0) * p.z;
    o += vec2(sin(uBeat * 40.0), cos(uBeat * 33.0)) * 0.02 * kick;
    float roll = (sin(t * 0.9) * 0.01 + kick * 0.02) * p.w * 3.0;
    vec2 c = rot(roll) * ((uv - 0.5) * vec2(uAspect, 1.0));
    return texture(uTex, mrep(c / vec2(uAspect, 1.0) + 0.5 + o));
}
)glsl", false, false});

    fx.push_back({"Film Grain", {"Amount", "Size", "Color", "Flicker"}, {0.4f, 0.3f, 0.3f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float sz = mix(1.0, 4.0, p.y);
    vec2 g = floor(uv * uRes / sz);
    float t = floor(uTime * 24.0);
    float n = hash21(g + t * 17.0) - 0.5;
    vec3 nc = vec3(n, hash21(g + t * 31.0 + 7.0) - 0.5, hash21(g + t * 53.0 + 3.0) - 0.5);
    vec3 grain = mix(vec3(n), nc, p.z);
    float fl = 1.0 + (hash21(vec2(t, 1.0)) - 0.5) * 0.3 * p.w;
    return vec4((c.rgb + grain * p.x * 0.6) * fl, c.a);
}
)glsl", false, false});

    fx.push_back({"Threshold", {"Level", "Softness", "Invert", "Color"}, {0.2f, 0.2f, 0.0f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = luma(c.rgb);
    float s = mix(0.005, 0.3, p.y);
    float m = ss(p.x - s, p.x + s, l);
    m = mix(m, 1.0 - m, step(0.5, p.z));
    vec3 col = mix(vec3(m), c.rgb * m * 1.5, p.w);
    return vec4(col, 1.0);
}
)glsl", false, false});

    fx.push_back({"Color Echo", {"Echoes", "Distance", "Angle", "Hue Step"}, {0.5f, 0.5f, 0.1f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    int n = int(mix(2.0, 6.0, p.x) + 0.5);
    float a = p.z * 6.28318;
    vec2 dir = vec2(cos(a), sin(a)) * vec2(1.0 / uAspect, 1.0) * mix(0.005, 0.05, p.y);
    vec4 base4 = texture(uTex, uv);
    vec3 acc = base4.rgb;
    float accA = base4.a;
    for (int i = 1; i < 6; ++i) {
        if (i >= n) break;
        float f = float(i);
        vec4 s4 = texture(uTex, mrep(uv + dir * f));
        vec3 s = s4.rgb;
        s = hueShift(s, p.w * 0.25 * f);
        acc = max(acc, s * (1.0 - f / float(n)));
        accA = max(accA, s4.a * (1.0 - f / float(n)));
    }
    return vec4(acc, accA);
}
)glsl", false, false});

    fx.push_back({"Spectrum Warp", {"Amount", "Range", "Direction", "Mirror"}, {0.5f, 0.7f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    bool horiz = p.z < 0.5;
    float x = horiz ? uv.x : uv.y;
    float xm = p.w > 0.5 ? abs(x * 2.0 - 1.0) : x;
    float s = spec(xm * mix(0.4, 1.0, p.y));
    float amt = p.x * 0.15 * s;
    vec2 q = horiz ? vec2(uv.x, uv.y + amt) : vec2(uv.x + amt, uv.y);
    return texture(uTex, mrep(q));
}
)glsl", false, false});

    fx.push_back({"Oscilloscope", {"Height", "Thickness", "Glow", "Hue"}, {0.5f, 0.4f, 0.5f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float w = wave(uv.x) * mix(0.1, 0.45, p.x);
    float d = abs(uv.y - 0.5 - w);
    float th = mix(0.002, 0.012, p.y);
    float line = ss(th * 2.0, th, d);
    float glow = exp(-d * mix(80.0, 12.0, p.z)) * 0.5;
    return vec4(c.rgb + hc(p.w) * (line + glow), 1.0);
}
)glsl", false, false});

    fx.push_back({"Pixel Smear", {"Length", "Angle", "Threshold", "Beat Pulse"}, {0.5f, 0.25f, 0.4f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float a = p.y * 6.28318;
    vec2 dir = vec2(cos(a), sin(a)) * vec2(1.0 / uAspect, 1.0);
    float len = p.x * 0.25 * (1.0 + p.w * 1.5 * exp(-fract(uBeat) * 4.0));
    vec4 start = texture(uTex, uv);
    vec3 best = start.rgb;
    float bestA = start.a;
    float bl = luma(best);
    for (int i = 1; i <= 24; ++i) {
        float t = float(i) / 24.0;
        vec4 s4 = texture(uTex, mrep(uv - dir * len * t));
        vec3 s = s4.rgb;
        float raw = luma(s);
        float l = raw * (1.0 - t);
        if (l > bl && raw > p.z) {
            best = s * (1.0 - t * 0.5);
            bestA = s4.a * (1.0 - t * 0.5);
            bl = l;
        }
    }
    return vec4(best, bestA);
}
)glsl", false, false});

    fx.push_back({"Anamorphic Streak", {"Intensity", "Length", "Threshold", "Tint"}, {0.4f, 0.6f, 0.5f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 base = texture(uTex, uv);
    float len = mix(0.05, 0.5, p.y);
    vec3 acc = vec3(0.0);
    float w = 0.0;
    for (int i = -16; i <= 16; ++i) {
        float t = float(i) / 16.0;
        float k = exp(-t * t * 3.0);
        vec3 s = texture(uTex, vec2(clamp(uv.x + t * len, 0.0, 1.0), uv.y)).rgb;
        acc += max(s - p.z, 0.0) * k;
        w += k;
    }
    acc /= w;
    return vec4(base.rgb + acc * hc(p.w) * p.x * 6.0, base.a);
}
)glsl", false, false});

    fx.push_back({"Dither", {"Levels", "Size", "Mono", "Mix"}, {0.2f, 0.3f, 0.0f, 1.0f}, R"glsl(
const float kBayer[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);

float bayer(vec2 p) {
    vec2 m = mod(floor(p), 4.0);
    return kBayer[int(m.x + m.y * 4.0)];
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float sz = floor(mix(1.0, 4.0, p.y) + 0.5);
    float th = bayer(uv * uRes / sz) / 16.0 - 0.5;
    float n = floor(mix(2.0, 8.0, p.x) + 0.5);
    vec3 src = p.z > 0.5 ? vec3(luma(c.rgb)) : c.rgb;
    vec3 d = clamp(floor(src * (n - 1.0) + 0.5 + th) / (n - 1.0), 0.0, 1.0);
    return vec4(mix(c.rgb, d, p.w), c.a);
}
)glsl", false, false});

    fx.push_back({"Block Glitch", {"Amount", "Block Size", "Rate", nullptr}, {0.4f, 0.5f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = mix(40.0, 6.0, p.y);
    vec2 cell = floor(uv * vec2(n * uAspect, n));
    float t = floor(uTime * mix(2.0, 20.0, p.z));
    float h = hash21(cell + t * 7.13);
    float on = step(1.0 - p.x * 0.6, h);
    vec2 jump = (vec2(hash21(cell + t), hash21(cell.yx + t * 3.7)) - 0.5) * 0.3 * on;
    vec3 col = texture(uTex, mrep(uv + jump)).rgb;
    float swap = on * step(0.5, hash21(cell + 9.1 + t));
    col = mix(col, col.gbr, swap * 0.6);
    return vec4(col, 1.0);
}
)glsl", false, false});

    fx.push_back({"Prism", {"Copies", "Spread", "Spin", "Beat Pulse"}, {0.4f, 0.4f, 0.4f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    int n = int(mix(3.0, 8.0, p.x) + 0.5);
    float r = mix(0.01, 0.08, p.y) * (1.0 + exp(-fract(uBeat) * 4.0) * p.w);
    vec3 acc = vec3(0.0);
    float accA = 0.0;
    for (int i = 0; i < 8; ++i) {
        if (i >= n) break;
        float f = float(i) / float(n);
        float a = f * 6.28318 + uTime * (p.z - 0.5) * 2.0;
        vec2 o = vec2(cos(a), sin(a)) * r * vec2(1.0 / uAspect, 1.0);
        vec4 s4 = texture(uTex, mrep(uv + o));
        acc += s4.rgb * hc(f);
        accA = max(accA, s4.a);
    }
    return vec4(acc * 2.0 / float(n), accA);
}
)glsl", false, false});

    fx.push_back({"Sphere Map", {"Radius", "Rotation", "Spin", "Light"}, {0.5f, 0.0f, 0.6f, 0.7f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    vec3 ro = vec3(0.0, 0.0, -3.0);
    vec3 rd = normalize(vec3(c, 2.0));
    float R = mix(0.6, 1.4, p.x);
    float b = dot(ro, rd);
    float cc = dot(ro, ro) - R * R;
    float h = b * b - cc;
    if (h < 0.0) return vec4(0.0);
    float t = -b - sqrt(h);
    vec3 pos = ro + rd * t;
    vec3 nn = normalize(pos);
    vec3 n = nn;
    n.xz = rot(p.y * 6.28318 + uTime * (p.z - 0.5) * 2.0) * n.xz;
    float u = atan(n.z, n.x) / (2.0 * PI) + 0.5;
    float v = asin(clamp(n.y, -1.0, 1.0)) / PI + 0.5;
    vec4 s4 = texture(uTex, vec2(u, v));
    vec3 col = s4.rgb;
    float diff = mix(1.0, 0.25 + 0.75 * max(dot(nn, normalize(vec3(-0.5, 0.6, -0.7))), 0.0), p.w);
    float rim = pow(1.0 - max(dot(nn, -rd), 0.0), 3.0) * p.w * 0.6;
    return vec4(col * diff + rim, s4.a);
}
)glsl", true, false});

    fx.push_back({"Cube Spin", {"Size", "Spin", "Tilt", "Edges"}, {0.5f, 0.5f, 0.4f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    vec3 ro = vec3(0.0, 0.0, -4.0);
    vec3 rd = normalize(vec3(c, 2.2));
    float ay = uTime * mix(0.0, 1.5, p.y);
    float ax = p.z * 1.2 - 0.3;
    ro.xz = rot(ay) * ro.xz;
    rd.xz = rot(ay) * rd.xz;
    ro.yz = rot(ax) * ro.yz;
    rd.yz = rot(ax) * rd.yz;
    float s = mix(0.6, 1.4, p.x);
    vec3 inv = 1.0 / (rd + vec3(0.00001));
    vec3 t1 = (-vec3(s) - ro) * inv;
    vec3 t2 = (vec3(s) - ro) * inv;
    vec3 tmin = min(t1, t2);
    vec3 tmax = max(t1, t2);
    float tn = max(max(tmin.x, tmin.y), tmin.z);
    float tf = min(min(tmax.x, tmax.y), tmax.z);
    if (tn > tf || tf < 0.0) return vec4(0.0);
    vec3 pos = ro + rd * tn;
    vec3 ap = abs(pos) / s;
    vec2 fuv;
    float shade;
    if (ap.x > ap.y && ap.x > ap.z) {
        fuv = pos.zy;
        shade = 0.8;
    } else if (ap.y > ap.z) {
        fuv = pos.xz;
        shade = 1.0;
    } else {
        fuv = pos.xy;
        shade = 0.65;
    }
    fuv = fuv / s * 0.5 + 0.5;
    vec4 s4 = texture(uTex, clamp(fuv, 0.0, 1.0));
    vec3 col = s4.rgb * shade;
    float e = ss(0.93, 0.99, max(abs(fuv.x - 0.5), abs(fuv.y - 0.5)) * 2.0);
    col = mix(col, hc(uTime * 0.1), e * p.w * 0.8);
    return vec4(col, mix(s4.a, 1.0, e * p.w * 0.8));
}
)glsl", true, false});

    fx.push_back({"Cylinder Wrap", {"Radius", "Spin", "Tilt", "Height"}, {0.5f, 0.6f, 0.4f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    vec3 ro = vec3(0.0, 0.0, -3.5);
    vec3 rd = normalize(vec3(c, 2.0));
    float tilt = (p.z - 0.5) * 0.8;
    ro.yz = rot(tilt) * ro.yz;
    rd.yz = rot(tilt) * rd.yz;
    float R = mix(0.6, 1.5, p.x);
    float a = dot(rd.xz, rd.xz);
    float b = dot(ro.xz, rd.xz);
    float cc = dot(ro.xz, ro.xz) - R * R;
    float h = b * b - a * cc;
    if (h < 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
    float t = (-b - sqrt(h)) / a;
    vec3 pos = ro + rd * t;
    float hgt = mix(0.9, 1.6, p.w);
    if (abs(pos.y) > hgt) return vec4(0.0, 0.0, 0.0, 1.0);
    float ang = atan(pos.x, pos.z) / (2.0 * PI) + 0.5 + uTime * (p.y - 0.5) * 0.5;
    vec2 tuv = mrep(vec2(ang * 2.0, pos.y / hgt * 0.5 + 0.5));
    vec3 nrm = normalize(vec3(pos.x, 0.0, pos.z));
    float shade = 0.35 + 0.65 * max(dot(nrm, -rd), 0.0);
    return vec4(texture(uTex, tuv).rgb * shade, 1.0);
}
)glsl", true, false});

    fx.push_back({"Floor Reflect", {"Horizon", "Fade out", "Ripple", "Blur"}, {0.5f, 0.5f, 0.4f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float hz = mix(0.35, 0.75, p.x);
    float k = 1.0 / max(1.0 - hz, 0.05);
    vec3 col;
    float colA;
    if (uv.y >= hz) {
        vec4 s4 = texture(uTex, clamp(vec2(uv.x, (uv.y - hz) * k), 0.0, 1.0));
        col = s4.rgb;
        colA = s4.a;
    } else {
        float d = hz - uv.y;
        float rp = sin(d * 60.0 + uTime * 2.0 + uv.x * 8.0) * 0.004 * p.z * (0.3 + d * 4.0);
        vec2 q = vec2(uv.x + rp, d * k);
        float bl = d * p.w * 0.05;
        vec4 acc = texture(uTex, clamp(q + vec2(bl, 0.0), 0.0, 1.0));
        acc += texture(uTex, clamp(q - vec2(bl, 0.0), 0.0, 1.0));
        acc += texture(uTex, clamp(q + vec2(0.0, bl), 0.0, 1.0));
        acc += texture(uTex, clamp(q - vec2(0.0, bl), 0.0, 1.0));
        float fade = 0.25 * (1.0 - ss(0.0, mix(0.15, 1.0, p.y), d)) * 0.85;
        col = acc.rgb * 0.25 * (1.0 - ss(0.0, mix(0.15, 1.0, p.y), d)) * 0.85;
        colA = acc.a * fade;
    }
    return vec4(col, colA);
}
)glsl", true, false});

    fx.push_back({"Plane 3D", {"Tilt X", "Tilt Y", "Perspective", "Swing"}, {0.5f, 0.5f, 0.4f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    float dist = mix(1.5, 6.0, p.z);
    vec3 ro = vec3(0.0, 0.0, -dist);
    vec3 rd = normalize(vec3(c, dist));
    float ay = (p.y - 0.5) * 2.4 + p.w * sin(uTime * 0.8) * 0.8;
    float ax = (p.x - 0.5) * 2.4 + p.w * sin(uTime * 0.6 + 1.0) * 0.4;
    ro.xz = rot(ay) * ro.xz;
    rd.xz = rot(ay) * rd.xz;
    ro.yz = rot(ax) * ro.yz;
    rd.yz = rot(ax) * rd.yz;
    if (rd.z < 0.0001) return vec4(0.0, 0.0, 0.0, 1.0);
    float t = -ro.z / rd.z;
    if (t < 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
    vec3 pos = ro + rd * t;
    vec2 q = pos.xy / vec2(uAspect, 1.0) * 0.5 + 0.5;
    float inside = step(0.0, q.x) * step(q.x, 1.0) * step(0.0, q.y) * step(q.y, 1.0);
    return vec4(texture(uTex, clamp(q, 0.0, 1.0)).rgb * inside, 1.0);
}
)glsl", true, false});

    fx.push_back({"Line Art", {"Sensitivity", "Thickness", "Glow", "Source Color"}, {0.55f, 0.3f, 0.5f, 0.0f}, R"glsl(
float edgeAt(vec2 uv, vec2 px) {
    float a = luma(texture(uTex, uv + px * vec2(-1.0, -1.0)).rgb);
    float b = luma(texture(uTex, uv + px * vec2(0.0, -1.0)).rgb);
    float c = luma(texture(uTex, uv + px * vec2(1.0, -1.0)).rgb);
    float d = luma(texture(uTex, uv + px * vec2(-1.0, 0.0)).rgb);
    float f = luma(texture(uTex, uv + px * vec2(1.0, 0.0)).rgb);
    float g = luma(texture(uTex, uv + px * vec2(-1.0, 1.0)).rgb);
    float h = luma(texture(uTex, uv + px * vec2(0.0, 1.0)).rgb);
    float i = luma(texture(uTex, uv + px * vec2(1.0, 1.0)).rgb);
    float gx = (c + 2.0 * f + i) - (a + 2.0 * d + g);
    float gy = (g + 2.0 * h + i) - (a + 2.0 * b + c);
    return length(vec2(gx, gy));
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 px = (0.8 + p.y * 3.0) / uRes;
    float e = edgeAt(uv, px);
    float lo = mix(0.7, 0.03, p.x);
    float line = ss(lo, lo + 0.25, e);
    float wide = edgeAt(uv, px * 4.0);
    float glow = ss(lo * 0.5, lo + 0.9, wide) * p.z * 0.6;
    vec3 base = texture(uTex, uv).rgb;
    vec3 tint = mix(vec3(1.0), base / max(max(base.r, max(base.g, base.b)), 0.001), p.w);
    return vec4(tint * (line + glow), 1.0);
}
)glsl", false, false});

    fx.push_back({"Mirror Fold", {"Folds", "Angle", "Zoom", "Drift"}, {0.45f, 0.3f, 0.45f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0) * mix(0.7, 3.0, p.z);
    float n = floor(mix(1.0, 6.0, p.x) + 0.5);
    float ang = p.y * PI + uTime * (p.w - 0.5) * 0.5;
    for (int i = 0; i < 6; ++i) {
        if (float(i) >= n) {
            break;
        }
        q = abs(q) - vec2(0.22 + 0.08 * sin(uTime * 0.3 + float(i)));
        q = rot(ang) * q;
    }
    q = q / vec2(uAspect, 1.0) + 0.5;
    return texture(uTex, mrep(q));
}
)glsl", false, false});

    fx.push_back({"Crystal Tunnel", {"Facets", "Depth", "Speed", "Shine"}, {0.45f, 0.5f, 0.55f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float n = floor(mix(3.0, 12.0, p.x) + 0.5);
    float seg = 2.0 * PI / n;
    float a = atan(c.y, c.x) + uTime * 0.05;
    float id = floor((a + seg * 0.5) / seg);
    float la = mod(a + seg * 0.5, seg) - seg * 0.5;
    float r = length(c);
    float rp = max(r * cos(la), 0.002);
    float z = 0.22 * mix(0.5, 1.8, p.y) / rp + uTime * (p.z - 0.5) * 4.0 + uKick * 0.3;
    float u = tan(la) * 0.5 + 0.5 + id * 0.37;
    vec4 s4 = texture(uTex, mrep(vec2(u, z * 0.5)));
    vec3 col = s4.rgb;
    float band = 0.7 + 0.3 * sin(z * 5.0);
    float cell = 0.55 + 0.45 * hash21(vec2(id, floor(z * 1.5)));
    float fog = ss(0.0, 0.45, rp);
    float edge = ss(0.93, 1.0, abs(la) / (seg * 0.5));
    vec3 tint = mix(vec3(1.0), col / max(max(col.r, max(col.g, col.b)), 0.001), 0.5);
    vec3 outc = col * band * cell * fog + tint * edge * p.w * fog * 0.9;
    return vec4(outc, clamp(max(s4.a * fog, edge * p.w * fog * 0.9 * s4.a), 0.0, 1.0));
}
)glsl", true, false});

    fx.push_back({"Mirror Corridor", {"Width", "Height", "Speed", "Fog"}, {0.5f, 0.45f, 0.55f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    vec2 q = c / vec2(mix(0.5, 1.6, p.x), mix(0.4, 1.4, p.y));
    float m = max(abs(q.x), abs(q.y));
    float z = 0.16 / max(m, 0.002) + uTime * (p.z - 0.5) * 3.0 + uKick * 0.2;
    bool side = abs(q.x) > abs(q.y);
    vec2 t = side ? vec2(q.y / max(abs(q.x), 0.0001) * 0.5 + 0.5, z * 0.5) : vec2(q.x / max(abs(q.y), 0.0001) * 0.5 + 0.5, z * 0.5);
    vec3 col = texture(uTex, mrep(t)).rgb;
    float shade = side ? 0.8 : (q.y < 0.0 ? 1.0 : 0.6);
    float fog = ss(0.0, mix(0.03, 0.5, p.w), m);
    float seam = ss(0.0, 0.02, abs(abs(q.x) - abs(q.y)));
    return vec4(col * shade * fog * (0.6 + 0.4 * seam), 1.0);
}
)glsl", true, false});

    fx.push_back({"Frame Tunnel", {"Frames", "Speed", "Twist", "Glow"}, {0.5f, 0.45f, 0.4f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float n = floor(mix(4.0, 10.0, p.x) + 0.5);
    float phase = fract(uTime * mix(0.0, 0.7, p.y) + floor(uBeat) * 0.0);
    vec3 col = vec3(0.0);
    float colA = 0.0;
    for (int i = 0; i < 11; ++i) {
        if (float(i) > n) {
            break;
        }
        float level = float(i) - 1.0 + phase;
        float s = pow(0.64, level);
        vec2 q = rot((p.z - 0.5) * level * 0.5) * c / s;
        vec2 t = q / vec2(uAspect, 1.0) + 0.5;
        if (t.x >= 0.0 && t.x <= 1.0 && t.y >= 0.0 && t.y <= 1.0) {
            float fade = ss(n - 0.5, n - 3.0, level) * exp(-max(level, 0.0) * 0.12);
            float edgeDist = min(min(t.x, 1.0 - t.x), min(t.y, 1.0 - t.y));
            float edge = ss(0.03, 0.0, edgeDist);
            vec4 s4 = texture(uTex, t);
            col = s4.rgb * fade + vec3(edge) * p.w * fade * 0.9;
            colA = clamp(s4.a * fade + edge * p.w * fade * 0.9, 0.0, 1.0);
        }
    }
    return vec4(col, colA);
}
)glsl", true, false});

    fx.push_back({"Crystal Facets", {"Cells", "Refraction", "Edge", "Spin"}, {0.4f, 0.55f, 0.5f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 g = (uv - 0.5) * vec2(uAspect, 1.0) * mix(3.0, 12.0, p.x);
    g = rot(uTime * (p.w - 0.5) * 0.4) * g;
    vec2 ip = floor(g);
    vec2 fp = fract(g);
    float d1 = 8.0;
    float d2 = 8.0;
    vec2 best = vec2(0.0);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 o = vec2(float(i), float(j));
            vec2 id = ip + o;
            vec2 h = vec2(hash21(id), hash21(id + 17.3));
            vec2 pt = o + 0.5 + 0.4 * sin(uTime * 0.6 + 6.2831 * h);
            float d = length(pt - fp);
            if (d < d1) {
                d2 = d1;
                d1 = d;
                best = id;
            } else if (d < d2) {
                d2 = d;
            }
        }
    }
    vec2 h = vec2(hash21(best + 3.1), hash21(best + 9.7)) * 2.0 - 1.0;
    vec2 q = uv + h * p.y * 0.12;
    vec4 s4 = texture(uTex, mrep(q));
    vec3 col = s4.rgb;
    float lit = 0.5 + 0.6 * dot(normalize(vec3(h, 0.8)), normalize(vec3(-0.4, 0.5, 0.8)));
    float line = 1.0 - ss(0.0, 0.1, d2 - d1);
    return vec4(col * lit + vec3(line) * p.z * 0.9, s4.a);
}
)glsl", true, false});

    fx.push_back({"Relief Light", {"Height", "Light Angle", "Shine", "Spin"}, {0.6f, 0.2f, 0.55f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = vec2(2.5) / uRes;
    float l = luma(texture(uTex, uv - vec2(px.x, 0.0)).rgb);
    float r = luma(texture(uTex, uv + vec2(px.x, 0.0)).rgb);
    float d = luma(texture(uTex, uv - vec2(0.0, px.y)).rgb);
    float u = luma(texture(uTex, uv + vec2(0.0, px.y)).rgb);
    float height = mix(4.0, 50.0, p.x);
    vec3 n = normalize(vec3((l - r) * height, (d - u) * height, 1.0));
    float ang = p.y * 6.28318 + uTime * (p.w - 0.5) * 2.0;
    vec3 light = normalize(vec3(cos(ang) * 0.8, sin(ang) * 0.8, 0.55));
    float diff = max(dot(n, light), 0.0);
    float spec = pow(max(dot(reflect(-light, n), vec3(0.0, 0.0, 1.0)), 0.0), 24.0) * p.z * 1.6;
    vec3 base = texture(uTex, uv - light.xy * luma(texture(uTex, uv).rgb) * 0.02 * p.x).rgb;
    return vec4(base * (0.3 + 0.95 * diff) + vec3(spec), 1.0);
}
)glsl", true, false});

    fx.push_back({"Glass Orb", {"Size", "Refraction", "Move", "Shine"}, {0.5f, 0.6f, 0.5f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    vec2 center = vec2(sin(uTime * 0.7) * 0.4 * uAspect, cos(uTime * 0.5) * 0.18) * p.z;
    float R = mix(0.12, 0.46, p.x);
    vec2 d = c - center;
    float r = length(d);
    vec4 base4 = texture(uTex, uv);
    vec3 base = base4.rgb;
    if (r > R * 1.4) {
        return vec4(base, base4.a);
    }
    float shadow = ss(R * 1.4, R, r) * 0.4;
    float z = sqrt(max(R * R - r * r, 0.0)) / R;
    vec3 n = normalize(vec3(d / R, z));
    float k = mix(0.9, -0.9, p.y);
    float disp = 0.05 * (1.0 - z);
    vec2 qr = (center + d * (k * (1.0 + disp))) / vec2(uAspect, 1.0) + 0.5;
    vec2 qg = (center + d * k) / vec2(uAspect, 1.0) + 0.5;
    vec2 qb = (center + d * (k * (1.0 - disp))) / vec2(uAspect, 1.0) + 0.5;
    vec4 gr = texture(uTex, mrep(qr));
    vec4 gg = texture(uTex, mrep(qg));
    vec4 gb = texture(uTex, mrep(qb));
    vec3 col = vec3(gr.r, gg.g, gb.b);
    float fresnel = pow(1.0 - z, 3.0);
    float spec = pow(max(dot(n, normalize(vec3(-0.4, 0.6, 0.7))), 0.0), 40.0) * p.w * 1.5;
    float spec2 = pow(max(dot(n, normalize(vec3(0.5, -0.5, 0.7))), 0.0), 30.0) * p.w * 0.4;
    vec3 glass = col * (0.8 + 0.3 * z) + fresnel * 0.35 * p.w + vec3(spec + spec2);
    float inside = ss(R, R - 0.006, r);
    vec3 outside = base * (1.0 - shadow);
    float glassA = clamp(max(max(gr.a, max(gg.a, gb.a)), fresnel * 0.35 * p.w + spec + spec2), 0.0, 1.0);
    return vec4(mix(outside, glass, inside), mix(base4.a, glassA, inside));
}
)glsl", true, false});

    fx.push_back({"Wormhole", {"Twist", "Depth", "Speed", "Glow"}, {0.6f, 0.5f, 0.55f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    float r = max(length(c), 0.001);
    float a = atan(c.y, c.x);
    float z = mix(0.3, 1.5, p.y) / pow(r, 0.7) + uTime * (p.z - 0.5) * 3.0 + uKick * 0.25;
    float spiral = a / (2.0 * PI) * 2.0 + z * (p.x - 0.5) * 1.2;
    vec4 s4 = texture(uTex, mrep(vec2(spiral, z * 0.5)));
    vec3 col = s4.rgb;
    float fog = ss(0.0, 0.55, r);
    float throat = exp(-r * 5.0) * p.w;
    vec3 glow = hc(uTime * 0.05 + z * 0.02) * throat * 1.6;
    float rim = pow(ss(0.55, 1.4, r), 2.0) * 0.35;
    return vec4(col * fog * (1.0 - rim) + glow, clamp(s4.a * fog * (1.0 - rim) + max(glow.r, max(glow.g, glow.b)), 0.0, 1.0));
}
)glsl", true, false});

    fx.push_back({"Carousel", {"Cards", "Spin", "Radius", "Tilt"}, {0.4f, 0.6f, 0.45f, 0.62f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float tilt = (p.w - 0.5) * 0.9;
    vec3 ro = vec3(0.0, 0.0, -3.4);
    vec3 rd = normalize(vec3(c, 2.2));
    ro.yz = rot(tilt) * ro.yz;
    rd.yz = rot(tilt) * rd.yz;
    float R = mix(0.8, 1.7, p.z);
    float n = floor(mix(3.0, 10.0, p.x) + 0.5);
    float gap = 0.1;
    float cardWidth = 2.0 * PI * R / n * (1.0 - 2.0 * gap);
    float H = min(cardWidth / (2.0 * 1.7778), 1.1);
    float a = dot(rd.xz, rd.xz);
    float b = dot(ro.xz, rd.xz);
    float cc = dot(ro.xz, ro.xz) - R * R;
    float disc = b * b - a * cc;
    vec3 col = vec3(0.0);
    float colA = 0.0;
    if (disc > 0.0) {
        float sq = sqrt(disc);
        for (int k = 0; k < 2; ++k) {
            float t = k == 0 ? (-b + sq) / a : (-b - sq) / a;
            vec3 pos = ro + rd * t;
            if (abs(pos.y) < H) {
                float ang = atan(pos.z, pos.x) + uTime * (p.y - 0.5) * 2.0;
                float f = fract(ang / (2.0 * PI) * n);
                if (f > gap && f < 1.0 - gap) {
                    float x = (f - gap) / (1.0 - 2.0 * gap);
                    vec2 t2 = vec2(k == 0 ? 1.0 - x : x, pos.y / (2.0 * H) + 0.5);
                    float edge = ss(0.0, 0.03, min(min(t2.x, 1.0 - t2.x), min(t2.y, 1.0 - t2.y)));
                    float shade = k == 0 ? 0.4 : 1.0;
                    vec4 s4 = texture(uTex, t2);
                    col = s4.rgb * shade * (0.55 + 0.45 * edge);
                    colA = s4.a;
                }
            }
        }
    }
    return vec4(col, colA);
}
)glsl", true, false});

    fx.push_back({"Tilt Shift", {"Focus", "Blur", "Band", "Saturate"}, {0.5f, 0.6f, 0.25f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float focus = mix(0.2, 0.8, p.x);
    float width = mix(0.02, 0.35, p.z);
    float dist = max(abs(uv.y - focus) - width, 0.0);
    float radius = dist * mix(0.0, 0.14, p.y);
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 16; ++i) {
        float a = float(i) * 2.39996;
        float r = sqrt((float(i) + 0.5) / 16.0) * radius;
        acc += texture(uTex, uv + vec2(cos(a) / uAspect, sin(a)) * r).rgb;
    }
    vec3 col = acc / 16.0;
    float l = luma(col);
    col = mix(vec3(l), col, 1.0 + p.w * 0.9);
    col = (col - 0.5) * (1.0 + p.w * 0.25) + 0.5;
    return vec4(max(col, 0.0), 1.0);
}
)glsl", true, false});

    fx.push_back({"Parallax Stack", {"Layers", "Spread", "Sway", "Fade out"}, {0.5f, 0.5f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(3.0, 8.0, p.x) + 0.5);
    vec2 sway = vec2(sin(uTime * 0.6), cos(uTime * 0.45)) * mix(0.0, 0.08, p.z) * (1.0 + uKick);
    vec3 col = vec3(0.0);
    vec3 glow = vec3(0.0);
    float colA = 0.0;
    float glowA = 0.0;
    for (int i = 0; i < 8; ++i) {
        if (float(i) >= n) {
            break;
        }
        float z = float(i) / max(n - 1.0, 1.0);
        float s = 1.0 - z * mix(0.05, 0.55, p.y);
        vec2 t = (uv - 0.5) / s + 0.5 - sway * (1.0 - z) * 2.0;
        if (t.x >= 0.0 && t.x <= 1.0 && t.y >= 0.0 && t.y <= 1.0) {
            float weight = mix(1.0, 0.3, z * p.w * 2.0);
            vec4 pane4 = texture(uTex, t);
            vec3 pane = pane4.rgb * weight;
            float edge = ss(0.02, 0.0, min(min(t.x, 1.0 - t.x), min(t.y, 1.0 - t.y)));
            col = max(col, pane);
            glow += pane * 0.05 + vec3(edge) * 0.12 * weight;
            colA = max(colA, pane4.a * weight);
            glowA += pane4.a * weight * 0.05 + edge * 0.12 * weight;
        }
    }
    return vec4(col + glow, clamp(colA + glowA, 0.0, 1.0));
}
)glsl", true, false});

    fx.push_back({"Kaleido Neon", {"Segments", "Edge Glow", "Hue", "Zoom"}, {0.35f, 0.7f, 0.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float n = floor(mix(3.0, 12.0, p.x) + 0.5);
    float seg = PI / n;
    float a = atan(c.y, c.x) + uTime * 0.06;
    float r = length(c) * pow(2.0, mix(1.0, -1.0, p.w));
    a = abs(mod(a, seg * 2.0) - seg);
    vec2 st = vec2(cos(a), sin(a)) * r / vec2(uAspect, 1.0) + 0.5;
    vec2 px = 4.0 / uRes;
    float tl = luma(texture(uTex, mrep(st + vec2(-px.x, -px.y))).rgb);
    float tr = luma(texture(uTex, mrep(st + vec2(px.x, -px.y))).rgb);
    float bl = luma(texture(uTex, mrep(st + vec2(-px.x, px.y))).rgb);
    float br = luma(texture(uTex, mrep(st + vec2(px.x, px.y))).rgb);
    float gx = (tr + br) - (tl + bl);
    float gy = (bl + br) - (tl + tr);
    float e = sqrt(gx * gx + gy * gy);
    vec4 base4 = texture(uTex, mrep(st));
    vec3 base = base4.rgb;
    float l = luma(base);
    float f = fract(l * 7.0 + uTime * 0.12);
    float iso = ss(0.09, 0.0, min(f, 1.0 - f));
    float edge = ss(0.0, 0.25, e * (2.0 + 14.0 * p.y));
    float line = max(iso * 0.9, edge);
    vec3 neon = hc(p.z + l * 1.1 + r * 0.5 + a * 0.2 + uTime * 0.04);
    float core = exp(-r * 4.0) * (0.4 + uKick);
    vec3 outc = base * base * 0.35 + neon * line * (1.3 + uKick * 1.2) + neon * core * 0.5;
    return vec4(outc, base4.a);
}
)glsl", false, false});

    fx.push_back({"Mandala Fold", {"Folds", "Offset", "Rotate", "Glow"}, {0.55f, 0.4f, 0.3f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 asp = vec2(uAspect, 1.0);
    vec2 c = (uv - 0.5) * asp * 2.2;
    float it = floor(mix(3.0, 9.0, p.x) + 0.5);
    vec3 acc = vec3(0.0);
    float accA = 0.0;
    float tot = 0.0;
    float depth = 0.0;
    for (int i = 0; i < 9; ++i) {
        if (float(i) >= it) {
            break;
        }
        c = abs(c) - vec2(mix(0.12, 0.7, p.y), 0.1 + 0.08 * sin(uTime * 0.2 + float(i)));
        c = rot(mix(0.0, 1.3, p.z) + uTime * 0.05 + float(i) * 0.31) * c;
        c *= 1.22;
        vec2 st = c / (asp * 2.2) + 0.5;
        float w = exp(-float(i) * 0.14);
        vec4 s4 = texture(uTex, mrep(st));
        acc += s4.rgb * w;
        accA += s4.a * w;
        tot += w;
        depth += length(c) * w;
    }
    acc /= tot;
    accA /= tot;
    depth /= tot;
    float l = luma(acc);
    float f = fract(l * 6.0 + depth * 0.8 - uTime * 0.1);
    float iso = ss(0.12, 0.0, min(f, 1.0 - f));
    vec3 neon = hc(l * 1.4 + depth * 0.35 + uTime * 0.03);
    vec3 outc = acc * acc * 0.8 + neon * l * l * p.w * 1.6 + neon * iso * (0.5 + p.w);
    outc *= 1.0 + uKick * 0.4;
    return vec4(outc, accA);
}
)glsl", false, false});

    fx.push_back({"Hue Feedback", {"Feedback", "Zoom", "Twist", "Hue Drift"}, {0.75f, 0.55f, 0.55f, 0.4f}, R"glsl(
vec3 hueRot(vec3 c, float a) {
    float cs = cos(a);
    float sn = sin(a);
    vec3 k = vec3(0.57735);
    return c * cs + cross(k, c) * sn + k * dot(k, c) * (1.0 - cs);
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float z = 1.0 - (p.y - 0.5) * 0.12;
    vec2 warp = vec2(sin(c.y * 9.0 + uTime * 0.7), cos(c.x * 9.0 + uTime * 0.6)) * 0.0025 * p.z;
    c = rot((p.z - 0.5) * 0.16) * (c * z) + warp;
    vec3 prev = texture(uPrev, c / vec2(uAspect, 1.0) + 0.5).rgb;
    prev = hueRot(prev, (p.w - 0.5) * 0.35 + uKick * 0.05);
    prev *= mix(0.0, 0.982, p.x);
    return vec4(max(cur.rgb, prev) + cur.rgb * 0.15, 1.0);
}
)glsl", false, true});
    fx.back().rateBody = R"glsl(
uniform float uFadeExact;

float fadeRate() {
    float r = clamp(uDelta * 60.0, 0.0, uFadeExact > 0.5 ? 30.0 : 6.0);
    return abs(r - 1.0) < 0.002 ? 1.0 : r;
}

vec3 fadeSettle(vec3 c, float f) {
    return ((uFadeExact > 0.5 && f > 0.0) || (f > 0.0 && f < 0.999)) ? fbRound(c) : c;
}

vec3 hueRot(vec3 c, float a) {
    float cs = cos(a);
    float sn = sin(a);
    vec3 k = vec3(0.57735);
    return c * cs + cross(k, c) * sn + k * dot(k, c) * (1.0 - cs);
}

vec4 effect(vec2 uv, vec4 p) {
    float rate = fbRate();
    float fade = fadeRate();
    vec4 cur = texture(uTex, uv);
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float z = fbPower(1.0 - (p.y - 0.5) * 0.12, rate);
    vec2 warp = vec2(sin(c.y * 9.0 + uTime * 0.7), cos(c.x * 9.0 + uTime * 0.6)) * 0.0025 * p.z * rate;
    c = rot((p.z - 0.5) * 0.16 * rate) * (c * z) + warp;
    vec3 prev = texture(uPrev, c / vec2(uAspect, 1.0) + 0.5).rgb;
    prev = hueRot(prev, ((p.w - 0.5) * 0.35 + uKick * 0.05) * rate);
    prev *= fbPower(mix(0.0, 0.982, p.x), fade);
    return vec4(max(cur.rgb, fadeSettle(prev, fade)) + cur.rgb * (0.15 * rate), 1.0);
}
)glsl";

    fx.push_back({"Star Burst", {"Rays", "Length", "Threshold", "Tint"}, {0.5f, 0.7f, 0.45f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 base = texture(uTex, uv);
    float n = floor(mix(3.0, 8.0, p.x) + 0.5);
    float len = mix(0.05, 0.4, p.y) * (1.0 + uKick * 0.6);
    float thr = mix(0.15, 0.95, p.z);
    vec3 acc = vec3(0.0);
    for (int k = 0; k < 8; ++k) {
        if (float(k) >= n) {
            break;
        }
        float a = float(k) * PI / n + uTime * 0.03;
        vec2 dir = vec2(cos(a) / uAspect, sin(a));
        for (int i = 1; i <= 7; ++i) {
            float t = float(i) / 7.0;
            float w = exp(-t * 3.2);
            vec3 s1 = texture(uTex, uv + dir * len * t).rgb;
            vec3 s2 = texture(uTex, uv - dir * len * t).rgb;
            acc += (max(s1 - thr, 0.0) + max(s2 - thr, 0.0)) * w;
        }
    }
    acc /= n * 1.4;
    vec3 tint = mix(vec3(1.0), hc(luma(acc) * 0.5 + uTime * 0.05), p.w);
    return vec4(base.rgb * 0.7 + acc * tint * 3.4, 1.0);
}
)glsl", false, false});

    fx.push_back({"Chrome Liquid", {"Height", "Env", "Shine", "Flow"}, {0.3f, 0.45f, 0.65f, 0.4f}, R"glsl(
float liquidField(vec2 q, float t) {
    return vn(q * 4.0 + vec2(t, -t * 0.7)) * 0.6 + vn(q * 9.0 - vec2(t * 1.3, t)) * 0.25;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 e = vec2(5.0) / uRes;
    float t = uTime * 0.25 * (0.2 + p.w);
    vec2 q = uv + vec2(vn(uv * 3.0 + t), vn(uv * 3.0 - t + 9.0)) * 0.03 * p.w;
    float k = mix(1.0, 9.0, p.x);
    float hx = (luma(texture(uTex, q + vec2(e.x, 0.0)).rgb) - luma(texture(uTex, q - vec2(e.x, 0.0)).rgb)) * k;
    float hy = (luma(texture(uTex, q + vec2(0.0, e.y)).rgb) - luma(texture(uTex, q - vec2(0.0, e.y)).rgb)) * k;
    vec2 d = vec2(0.012, 0.012);
    float nx = (liquidField(uv + vec2(d.x, 0.0), t) - liquidField(uv - vec2(d.x, 0.0), t)) * 2.4 * (0.4 + p.w);
    float ny = (liquidField(uv + vec2(0.0, d.y), t) - liquidField(uv - vec2(0.0, d.y), t)) * 2.4 * (0.4 + p.w);
    vec3 n = normalize(vec3(-(hx + nx), -(hy + ny), 1.0));
    vec3 r = reflect(vec3(0.0, 0.0, -1.0), n);
    float sky = ss(-0.6, 0.9, r.y);
    float band = exp(-pow((r.y - 0.15) * 5.0, 2.0));
    float box = ss(0.45, 0.8, r.x) * ss(0.1, 0.7, r.y) + ss(-0.45, -0.8, r.x) * ss(-0.1, 0.5, r.y) * 0.7;
    vec3 env = mix(vec3(0.02, 0.025, 0.05), vec3(0.7, 0.82, 1.0), sky) + vec3(1.0, 0.75, 0.5) * band * 0.9 + vec3(1.0) * box * 0.8;
    vec3 tint = hc(r.x * 0.4 + r.y * 0.3 + p.y + uTime * 0.03);
    vec3 chrome = mix(env, env * tint * 1.7, p.y * 0.85);
    vec4 src4 = texture(uTex, q);
    vec3 src = src4.rgb;
    float spec = pow(max(dot(r, normalize(vec3(0.4, 0.6, 0.7))), 0.0), mix(8.0, 70.0, p.z));
    vec3 outc = chrome * (0.5 + 0.9 * p.z) + spec * 0.9 + src * 0.1;
    return vec4(outc, src4.a);
}
)glsl", true, false});

    fx.push_back({"Image Terrain", {"Height", "Tilt", "Fly", "Fog"}, {0.55f, 0.5f, 0.7f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float pitch = mix(0.05, 0.45, p.y);
    vec3 rd = normalize(vec3(c.x, c.y, 1.3));
    rd.yz = rot(-pitch) * rd.yz;
    vec3 ro = vec3(0.0, 0.8, 0.0);
    float fly = (p.z - 0.5) * 2.0 * uTime * 0.35 + uKick * 0.05;
    float height = mix(0.2, 0.9, p.x);
    float t = 0.1;
    float hit = -1.0;
    float prevT = t;
    float prevD = 1.0;
    for (int i = 0; i < 64; ++i) {
        vec3 pos = ro + rd * t;
        vec2 g = pos.xz * 0.45 + vec2(0.5, 0.5 + fly);
        float h = luma(texture(uTex, mrep(g)).rgb) * height;
        float d = pos.y - h;
        if (d < 0.0) {
            float k = prevD / max(prevD - d, 0.00001);
            hit = mix(prevT, t, k);
            break;
        }
        prevT = t;
        prevD = d;
        t += max(0.02, d * 0.5) + t * 0.01;
        if (t > 16.0) {
            break;
        }
    }
    float fogk = mix(0.28, 0.04, p.w);
    vec3 horizonCol = hc(0.85 + uTime * 0.02);
    vec3 col;
    float colA = 0.0;
    if (hit > 0.0) {
        vec3 pos = ro + rd * hit;
        vec2 g = pos.xz * 0.45 + vec2(0.5, 0.5 + fly);
        vec4 src4 = texture(uTex, mrep(g));
        vec3 src = src4.rgb;
        vec2 e = vec2(0.012, 0.0);
        float h0 = luma(src);
        float hx = luma(texture(uTex, mrep(g + e.xy)).rgb) - luma(texture(uTex, mrep(g - e.xy)).rgb);
        float hz = luma(texture(uTex, mrep(g + e.yx)).rgb) - luma(texture(uTex, mrep(g - e.yx)).rgb);
        vec3 nrm = normalize(vec3(-hx * height * 12.0, 1.0, -hz * height * 12.0));
        float dif = max(dot(nrm, normalize(vec3(0.5, 0.8, 0.3))), 0.0);
        col = src * (0.35 + 1.1 * dif) + hc(h0 * 0.8 + 0.1) * pow(h0, 3.0) * 0.5;
        float fog = exp(-hit * fogk);
        col = mix(horizonCol * 0.25, col, fog);
        colA = src4.a * fog;
    } else {
        float hz = exp(-pow((rd.y + 0.02) * 12.0, 2.0));
        float up = ss(0.0, 0.5, rd.y);
        col = mix(horizonCol * 0.25, vec3(0.02, 0.02, 0.06), up) + horizonCol * hz * 0.6;
    }
    return vec4(col, colA);
}
)glsl", true, false});

    fx.push_back({"Hyperspace", {"Speed", "Streaks", "Chroma", "Flash"}, {0.6f, 0.55f, 0.4f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = uv - 0.5;
    vec2 cc = c * vec2(uAspect, 1.0);
    float r = length(cc);
    float amt = mix(0.03, 0.4, p.x) * (1.0 + uKick * 0.9);
    vec3 acc = vec3(0.0);
    float tot = 0.0;
    for (int i = 0; i < 14; ++i) {
        float t = float(i) / 13.0;
        float w = 1.0 - t * 0.7;
        float zr = 1.0 - amt * t;
        acc.r += texture(uTex, 0.5 + c * (zr - p.z * 0.03 * t)).r * w;
        acc.g += texture(uTex, 0.5 + c * zr).g * w;
        acc.b += texture(uTex, 0.5 + c * (zr + p.z * 0.03 * t)).b * w;
        tot += w;
    }
    acc /= tot;
    float a = atan(cc.y, cc.x);
    vec3 stars = vec3(0.0);
    for (int layer = 0; layer < 3; ++layer) {
        float fl = float(layer);
        float lanes = 46.0 + fl * 31.0;
        float ang = a / (2.0 * PI) * lanes;
        float cell = floor(ang);
        float lane = abs(fract(ang) - 0.5);
        float h = hash21(vec2(cell, fl + 3.0));
        float head = pow(fract(h * 7.0 - uTime * mix(0.1, 1.1, p.x) * (0.5 + h)), 2.0) * 1.2;
        float behind = head - r;
        float tail = (0.12 + 0.5 * p.y) * r + 0.02;
        float streak = behind > 0.0 && behind < tail ? 1.0 - behind / tail : 0.0;
        float thin = ss(0.18, 0.0, lane);
        stars += hc(h + fl * 0.2) * streak * thin * ss(0.04, 0.3, r) * (0.5 + h);
    }
    float flash = exp(-r * 3.5) * uKick * p.w * 1.6 + exp(-r * 10.0) * 0.25 * p.w;
    return vec4(acc * (0.85 - 0.25 * p.y) + stars * (0.6 + 1.2 * p.y) + vec3(flash), 1.0);
}
)glsl", true, false});

    fx.push_back({"Shatter", {"Shards", "Explode", "Edge", "Spin"}, {0.5f, 0.4f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 asp = vec2(uAspect, 1.0);
    vec2 c = (uv - 0.5) * asp;
    float scale = mix(3.0, 11.0, p.x);
    vec2 g = c * scale;
    vec2 n = floor(g);
    vec2 f = fract(g);
    vec2 mr = vec2(0.0);
    vec2 mg = vec2(0.0);
    float d1 = 8.0;
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 o = vec2(float(i), float(j));
            vec2 jit = 0.5 + 0.4 * sin(uTime * 0.3 + 6.28318 * vec2(hash21(n + o), hash21(n + o + 7.7)));
            vec2 r = o + jit - f;
            float d = dot(r, r);
            if (d < d1) {
                d1 = d;
                mr = r;
                mg = o;
            }
        }
    }
    float d2 = 8.0;
    for (int j = -2; j <= 2; ++j) {
        for (int i = -2; i <= 2; ++i) {
            vec2 o = mg + vec2(float(i), float(j));
            vec2 jit = 0.5 + 0.4 * sin(uTime * 0.3 + 6.28318 * vec2(hash21(n + o), hash21(n + o + 7.7)));
            vec2 r = o + jit - f;
            vec2 dv = r - mr;
            if (dot(dv, dv) > 0.00001) {
                d2 = min(d2, dot(0.5 * (mr + r), normalize(dv)));
            }
        }
    }
    vec2 id = n + mg;
    float hsh = hash21(id);
    vec2 center = (id + 0.5 + 0.4 * sin(uTime * 0.3 + 6.28318 * vec2(hash21(id), hash21(id + 7.7)))) / scale;
    float burst = p.y * (0.25 + 0.75 * exp(-fract(uBeat) * 2.5) + uKick * 0.5);
    vec2 dir = normalize(center + vec2(0.0001));
    vec2 off = dir * burst * (0.25 + 0.75 * hsh) * 0.35;
    float ang = (hsh - 0.5) * p.w * 5.0 * burst;
    vec2 q = center + rot(ang) * (c - center) - off;
    vec4 s4 = texture(uTex, mrep(q / asp + 0.5));
    vec3 col = s4.rgb * (0.7 + 0.35 * hsh);
    float edge = ss(0.07, 0.0, d2);
    vec3 neon = hc(hsh + uTime * 0.05);
    col += neon * edge * p.z * (0.9 + burst * 2.0);
    col += neon * 0.12 * burst * hsh;
    return vec4(col, s4.a);
}
)glsl", false, false});

    fx.push_back({"Person Key", {"Mode", "Softness", "Backdrop", "Color"}, {0.0f, 0.4f, 0.0f, 0.55f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    if (uPersonOn < 0.5) {
        return src;
    }
    float m = personMask(uv);
    float w = mix(0.04, 0.45, p.y);
    float k = ss(0.5 - w, 0.5 + w, m);
    vec3 tint = hc(p.w);
    vec3 back = mix(vec3(0.0), tint * 0.6, p.z);
    float mode = floor(p.x * 3.999);
    vec3 col;
    if (mode < 0.5) {
        col = mix(back, src.rgb, k);
    } else if (mode < 1.5) {
        col = mix(src.rgb, back, k);
    } else if (mode < 2.5) {
        col = mix(back, tint, k);
    } else {
        vec2 o = vec2(0.012 / uAspect, 0.012) * mix(0.6, 2.5, p.y);
        float b = (personMask(uv + vec2(o.x, 0.0)) + personMask(uv - vec2(o.x, 0.0)) + personMask(uv + vec2(0.0, o.y)) + personMask(uv - vec2(0.0, o.y))) * 0.25;
        float edge = clamp(abs(m - b) * 5.0, 0.0, 1.0);
        col = src.rgb * (0.25 + 0.75 * p.z) + tint * edge * 1.6;
    }
    return vec4(col, 1.0);
}
)glsl", false, false});

    fx.push_back({"Frosted Glass", {"Frost", "Grain", "Milk", "Beat Pulse"}, {0.5f, 0.5f, 0.35f, 0.3f}, R"glsl(
vec2 fgHash(vec2 q) {
    return vec2(hash21(q), hash21(q + 17.31));
}

vec4 effect(vec2 uv, vec4 p) {
    float pulse = 1.0 + p.w * 1.5 * exp(-fract(uBeat) * 4.0);
    float radius = mix(0.002, 0.03, p.x) * pulse;
    vec2 cell = floor(uv * uRes * 0.5);
    vec2 jitter = fgHash(cell + floor(uTime * 2.0)) - 0.5;
    float turn = hash21(cell) * 6.28318;
    vec4 acc = vec4(0.0);
    float weight = 0.0;
    for (int i = 0; i < 28; ++i) {
        float f = (float(i) + 0.5) / 28.0;
        float a = float(i) * 2.39996 + turn;
        float r = sqrt(f);
        vec2 o = vec2(cos(a), sin(a)) * r * radius * vec2(1.0 / uAspect, 1.0);
        vec2 g = jitter * p.y * 0.012 * (0.4 + r) * vec2(1.0 / uAspect, 1.0);
        float w = 1.0 - 0.5 * r;
        acc += texture(uTex, mrep(uv + o + g)) * w;
        weight += w;
    }
    vec3 col = acc.rgb / weight;
    float frost = vn(uv * uRes * 0.35 + uTime * 0.2);
    col += (frost - 0.5) * p.y * 0.06;
    float lift = p.z * 0.35;
    col = mix(col, vec3(luma(col) * 0.6 + 0.55), lift * 0.5) + vec3(lift * 0.12);
    return vec4(col, acc.a / weight);
}
)glsl", false, false});

    fx.push_back({"Prism Glass", {"Facets", "Refraction", "Dispersion", "Shine"}, {0.4f, 0.35f, 0.4f, 0.35f}, R"glsl(
vec2 pgHash(vec2 q) {
    return vec2(hash21(q), hash21(q + 31.7));
}

vec4 effect(vec2 uv, vec4 p) {
    float scale = mix(3.0, 14.0, p.x);
    vec2 q = uv * vec2(uAspect, 1.0) * scale;
    vec2 base = floor(q);
    float d1 = 8.0;
    float d2 = 8.0;
    vec2 id = vec2(0.0);
    vec2 center = vec2(0.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 n = base + vec2(float(x), float(y));
            vec2 h = pgHash(n);
            vec2 f = n + 0.5 + (h - 0.5) * (0.7 + 0.15 * sin(uTime * 0.6 + h.x * 6.28318));
            float d = length(q - f);
            if (d < d1) {
                d2 = d1;
                d1 = d;
                id = n;
                center = f;
            } else if (d < d2) {
                d2 = d;
            }
        }
    }
    vec2 dir = (pgHash(id + 7.0) - 0.5) * 2.0;
    float pulse = 1.0 + 0.6 * exp(-fract(uBeat) * 4.0) * p.w;
    float refr = mix(0.004, 0.06, p.y);
    vec2 o = (dir * refr + (center - q) * refr * 0.35) * vec2(1.0 / uAspect, 1.0);
    float disp = p.z * 0.9;
    vec4 pr = texture(uTex, mrep(uv + o * (1.0 + disp)));
    vec4 pg = texture(uTex, mrep(uv + o));
    vec4 pb = texture(uTex, mrep(uv + o * (1.0 - disp)));
    vec3 col = vec3(pr.r, pg.g, pb.b);
    float tone = 0.82 + 0.3 * hash21(id + 3.0);
    float rim = 1.0 - ss(0.0, 0.07, d2 - d1);
    vec3 spark = hc(hash21(id) + uTime * 0.05);
    col = col * tone + rim * p.w * 0.9 * pulse * mix(vec3(1.0), spark, 0.45);
    float glint = pow(max(dot(normalize(vec3(dir, 0.8)), normalize(vec3(-0.4, 0.6, 0.7))), 0.0), 18.0);
    col += glint * p.w * 0.25;
    return vec4(col, max(pg.a, max(pr.a, pb.a)));
}
)glsl", false, false});
    appendFeedbackEffects(fx);
    appendTransformEffects(fx);
}

}
