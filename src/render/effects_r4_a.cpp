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

void appendRound4EffectsA(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Soft Crop", {"Left", "Right", "Top", "Bottom", "Softness", "Roundness"}, {0.1f, 0.1f, 0.1f, 0.1f, 0.2f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    vec2 lo = vec2(p.x * 0.5, paramAt(3) * 0.5);
    vec2 hi = vec2(1.0 - p.y * 0.5, 1.0 - p.z * 0.5);
    vec2 centre = (lo + hi) * 0.5;
    vec2 half_ = max((hi - lo) * 0.5, vec2(0.0005));
    vec2 a = vec2(uAspect, 1.0);
    float r = paramAt(5) * min(half_.x * uAspect, half_.y);
    vec2 q = abs((uv - centre) * a) - half_ * a + r;
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
    float soft = paramAt(4) * 0.15 + 0.0015;
    float m = 1.0 - ss(-soft, 0.0, d);
    return s * m;
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Shape Mask", {"Shape", "Size", "Softness", "Position X", "Position Y", "Width", "Angle", "Invert"}, {0.0f, 0.5f, 0.2f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float shape = floor(p.x * 3.999);
    vec2 a = vec2(uAspect, 1.0);
    vec2 c = (uv - vec2(paramAt(3), 1.0 - paramAt(4))) * a;
    c = rot(paramAt(6) * 6.28318) * c;
    float size = mix(0.02, 1.2, p.y);
    float stretch = mix(0.25, 4.0, paramAt(5) * paramAt(5));
    float soft = p.z * 0.5 + 0.002;
    float m = 0.0;
    if (shape < 0.5) {
        float d = length(c / vec2(sqrt(stretch), 1.0 / sqrt(stretch))) - size * 0.5;
        m = 1.0 - ss(-soft * 0.5, soft * 0.5, d);
    } else if (shape < 1.5) {
        vec2 b = vec2(size * 0.5 * sqrt(stretch), size * 0.5 / sqrt(stretch));
        vec2 q = abs(c) - b;
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
        m = 1.0 - ss(-soft * 0.5, soft * 0.5, d);
    } else if (shape < 2.5) {
        float edge = (size - 0.6) * 1.2;
        m = 1.0 - ss(edge - soft, edge + soft, c.x);
    } else {
        float d = length(c / vec2(sqrt(stretch), 1.0 / sqrt(stretch)));
        m = 1.0 - ss(0.0, size * 0.5 + soft, d);
    }
    m = paramAt(7) > 0.5 ? 1.0 - m : m;
    return s * clamp(m, 0.0, 1.0);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Bokeh", {"Size", "Highlights", "Threshold", "Mix"}, {0.4f, 0.6f, 0.6f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float radius = p.x * 0.04;
    vec3 acc = vec3(0.0);
    float wsum = 0.0;
    const float golden = 2.39996323;
    for (int i = 0; i < 48; ++i) {
        float fi = float(i) + 0.5;
        float r = sqrt(fi / 48.0) * radius;
        vec2 off = vec2(cos(fi * golden), sin(fi * golden)) * r / vec2(uAspect, 1.0);
        vec3 s = texture(uTex, uv + off).rgb;
        float w = 1.0 + p.y * 8.0 * ss(p.z, 1.0, luma(s));
        acc += s * w;
        wsum += w;
    }
    vec3 o = acc / wsum;
    return vec4(mix(c.rgb, o, p.w), c.a);
}
)glsl"));

    fx.push_back(wide("Keystone", {"Top Left X", "Top Left Y", "Top Right X", "Top Right Y", "Bottom Left X", "Bottom Left Y", "Bottom Right X", "Bottom Right Y"}, {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}, R"glsl(
float ksCross(vec2 a, vec2 b) {
    return a.x * b.y - a.y * b.x;
}

vec2 ksInverse(vec2 q, vec2 a, vec2 b, vec2 c, vec2 d) {
    vec2 e = b - a;
    vec2 f = d - a;
    vec2 g = a - b + c - d;
    vec2 h = q - a;
    float k2 = ksCross(g, f);
    float k1 = ksCross(e, f) + ksCross(h, g);
    float k0 = ksCross(h, e);
    if (abs(k2) < 0.00001) {
        float v = -k0 / k1;
        float u = (h.x - f.x * v) / (e.x + g.x * v);
        return vec2(u, v);
    }
    float w = k1 * k1 - 4.0 * k0 * k2;
    if (w < 0.0) {
        return vec2(-1.0);
    }
    w = sqrt(w);
    float v1 = (-k1 - w) / (2.0 * k2);
    float u1 = (h.x - f.x * v1) / (e.x + g.x * v1);
    float v2 = (-k1 + w) / (2.0 * k2);
    float u2 = (h.x - f.x * v2) / (e.x + g.x * v2);
    bool ok1 = v1 >= 0.0 && v1 <= 1.0 && u1 >= 0.0 && u1 <= 1.0;
    return ok1 ? vec2(u1, v1) : vec2(u2, v2);
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 tl = vec2(0.0, 1.0) + (vec2(paramAt(0), -paramAt(1)) - vec2(0.5, -0.5)) * 0.6;
    vec2 tr = vec2(1.0, 1.0) + (vec2(paramAt(2), -paramAt(3)) - vec2(0.5, -0.5)) * 0.6;
    vec2 bl = vec2(0.0, 0.0) + (vec2(paramAt(4), -paramAt(5)) - vec2(0.5, -0.5)) * 0.6;
    vec2 br = vec2(1.0, 0.0) + (vec2(paramAt(6), -paramAt(7)) - vec2(0.5, -0.5)) * 0.6;
    vec2 t = ksInverse(uv, bl, br, tr, tl);
    if (t.x < 0.0 || t.x > 1.0 || t.y < 0.0 || t.y > 1.0) {
        return vec4(0.0);
    }
    return texture(uTex, t);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Emboss", {"Strength", "Angle", "Colour", "Mix"}, {0.5f, 0.125f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float ang = p.y * 6.28318;
    vec2 d = vec2(cos(ang), sin(ang)) * mix(1.0, 4.0, p.x) / uRes;
    float a = luma(texture(uTex, uv - d).rgb);
    float b = luma(texture(uTex, uv + d).rgb);
    float e = clamp(0.5 + (a - b) * mix(1.0, 6.0, p.x), 0.0, 1.0);
    vec3 o = mix(vec3(e), c.rgb * (e * 2.0), p.z);
    return vec4(mix(c.rgb, o, p.w) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Triangle Mosaic", {"Size", "Edges", "Beat Pulse"}, {0.45f, 0.2f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float size = mix(0.01, 0.12, p.x * p.x) * (1.0 + p.z * 0.5 * exp(-fract(uBeat) * 5.0));
    vec2 q = uv * vec2(uAspect, 1.0) / size;
    const float h = 0.8660254;
    vec2 k = vec2(q.x - q.y / h * 0.5, q.y / h);
    vec2 cell = floor(k);
    vec2 f = fract(k);
    bool upper = f.x + f.y > 1.0;
    vec2 cen = cell + (upper ? vec2(2.0 / 3.0) : vec2(1.0 / 3.0));
    vec2 back = vec2(cen.x + cen.y * 0.5, cen.y * h);
    vec2 suv = back * size / vec2(uAspect, 1.0);
    vec4 c = texture(uTex, clamp(suv, 0.0, 1.0));
    float edge = min(min(f.x, f.y), abs(1.0 - f.x - f.y));
    float line = 1.0 - ss(0.0, 0.05, edge);
    return vec4(c.rgb * (1.0 - line * p.y), c.a);
}
)glsl"));

    fx.push_back(wide("Datamosh", {"Hold", "Block Size", "Drift", "Beat Reset"}, {0.6f, 0.4f, 0.5f, 0.5f}, R"glsl(
vec2 h22c(vec2 q) {
    return vec2(hash21(q), hash21(q + 7.7));
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    if (textureSize(uPrev, 0).x <= 1) {
        return cur;
    }
    float rate = fbRate();
    float bs = mix(4.0, 48.0, p.y) / uRes.y;
    vec2 cell = floor(uv / vec2(bs / uAspect, bs));
    float beatSeed = floor(uBeat);
    float reset = p.w > 0.01 && hash21(cell + beatSeed * 3.17) < p.w * exp(-fract(uBeat) * 8.0) ? 1.0 : 0.0;
    vec2 px = 2.0 / uRes;
    float gx = luma(texture(uTex, uv + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(texture(uTex, uv + vec2(0.0, px.y)).rgb) - luma(texture(uTex, uv - vec2(0.0, px.y)).rgb);
    vec2 drift = (vec2(gx, gy) * (p.z - 0.5) * 0.08 + (h22c(cell) - 0.5) * p.z * 0.004) * rate;
    vec3 prev = texture(uPrev, clamp(uv - drift, 0.0, 1.0)).rgb;
    float keep = p.x * (1.0 - reset);
    vec3 o = mix(cur.rgb, prev, fbPower(clamp(keep * 0.98, 0.0, 0.98), rate));
    return vec4(fbSettle(o, rate), cur.a);
}
)glsl"));
    fx.back().usesPrevious = true;

    fx.push_back(wide("Old Film", {"Scratches", "Dust", "Flicker", "Sepia", "Jitter", "Vignette"}, {0.4f, 0.4f, 0.3f, 0.6f, 0.2f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float frame = floor(uTime * 18.0);
    vec2 q = uv + vec2(0.0, (hash21(vec2(frame, 1.3)) - 0.5) * paramAt(4) * 0.01);
    vec4 c = texture(uTex, clamp(q, 0.0, 1.0));
    vec3 col = c.rgb;
    float l = luma(col);
    vec3 sepia = vec3(l) * vec3(1.07, 0.9, 0.68);
    col = mix(col, sepia, paramAt(3));
    col *= 1.0 - p.z * 0.25 * hash21(vec2(frame, 4.1));
    for (int i = 0; i < 3; ++i) {
        float fi = float(i);
        float on = step(1.0 - p.x * 0.8, hash21(vec2(frame, fi + 9.0)));
        float x = hash21(vec2(frame + fi * 3.1, 2.0));
        float w = 0.0007 + hash21(vec2(fi, frame)) * 0.0015;
        float line = 1.0 - ss(0.0, w, abs(uv.x - x - sin(uv.y * 9.0 + fi) * 0.003));
        col = mix(col, vec3(0.92, 0.9, 0.85) * (hash21(vec2(fi, 3.0)) > 0.5 ? 1.0 : 0.15), line * on * 0.8);
    }
    vec2 cell = floor(uv * vec2(uAspect, 1.0) * 60.0);
    float speck = step(1.0 - p.y * 0.012, hash21(cell + frame * 1.37));
    col = mix(col, vec3(hash21(cell) > 0.5 ? 0.05 : 0.9), speck);
    col += (hash21(uv * uRes + frame) - 0.5) * 0.08 * p.y;
    vec2 v = (uv - 0.5) * vec2(uAspect, 1.0);
    col *= 1.0 - paramAt(5) * ss(0.35, 1.0, length(v));
    return vec4(clamp(col, 0.0, 1.0) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("LED Screen", {"Pitch", "Dot Size", "Gap Darkness", "Glow"}, {0.35f, 0.7f, 0.9f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float pitch = mix(4.0, 40.0, p.x * p.x) / uRes.y;
    vec2 g = uv * vec2(uAspect, 1.0) / pitch;
    vec2 cell = floor(g) + 0.5;
    vec2 suv = cell * pitch / vec2(uAspect, 1.0);
    vec4 c = texture(uTex, clamp(suv, 0.0, 1.0));
    float d = length(fract(g) - 0.5);
    float r = mix(0.15, 0.5, p.y);
    float dot_ = 1.0 - ss(r * 0.75, r, d);
    float glow = exp(-d * d * 12.0) * p.w;
    vec3 o = c.rgb * (dot_ + glow) + c.rgb * (1.0 - p.z) * (1.0 - dot_);
    return vec4(clamp(o, 0.0, 1.0), c.a);
}
)glsl"));

    fx.push_back(wide("Lens Flare", {"Intensity", "Threshold", "Ghosts", "Tint", "Streak"}, {0.6f, 0.45f, 0.5f, 0.1f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 best = vec2(0.5);
    float bl = 0.0;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            vec2 s = (vec2(float(x), float(y)) + 0.5) / 8.0;
            float l = luma(texture(uTex, s).rgb);
            if (l > bl) {
                bl = l;
                best = s;
            }
        }
    }
    float amt = ss(p.y, 1.0, bl) * p.x * 1.5;
    vec2 a = vec2(uAspect, 1.0);
    vec3 tint = mix(vec3(1.0, 0.85, 0.6), hc(p.w), 0.6);
    vec3 add = vec3(0.0);
    float d0 = length((uv - best) * a);
    add += tint * exp(-d0 * 18.0) * 0.9;
    add += tint * exp(-abs((uv.y - best.y) * 60.0)) * exp(-abs(uv.x - best.x) * 2.0) * paramAt(4);
    int n = int(mix(0.0, 6.0, p.z));
    for (int i = 0; i < 6; ++i) {
        if (i >= n) {
            break;
        }
        float k = -0.4 - float(i) * 0.35;
        vec2 gpos = 0.5 + (best - 0.5) * k;
        float r = 0.02 + float(i) * 0.015;
        float g = 1.0 - ss(r * 0.7, r, length((uv - gpos) * a));
        add += hc(p.w + float(i) * 0.13) * g * 0.18;
    }
    return vec4(clamp(c.rgb + add * amt * c.a, 0.0, 1.0), c.a);
}
)glsl"));

    fx.push_back(wide("ASCII", {"Size", "Colour", "Contrast", "Background"}, {0.3f, 1.0f, 0.5f, 0.0f}, R"glsl(
float asciiGlyph(int level, vec2 f) {
    int bits = 0;
    if (level == 1) bits = 4;
    else if (level == 2) bits = 4100;
    else if (level == 3) bits = 14336;
    else if (level == 4) bits = 459200;
    else if (level == 5) bits = 4357252;
    else if (level == 6) bits = 22511061;
    else if (level == 7) bits = 11512810;
    else if (level == 8) bits = 29014715;
    else if (level == 9) bits = 33412991;
    ivec2 cell = ivec2(floor(f * 5.0));
    if (cell.x < 0 || cell.x > 4 || cell.y < 0 || cell.y > 4) {
        return 0.0;
    }
    int idx = cell.x + cell.y * 5;
    return float((bits >> idx) & 1);
}

vec4 effect(vec2 uv, vec4 p) {
    float size = mix(6.0, 32.0, p.x) / uRes.y;
    vec2 g = uv * vec2(uAspect, 1.0) / size;
    vec2 cell = floor(g);
    vec2 suv = (cell + 0.5) * size / vec2(uAspect, 1.0);
    vec4 c = texture(uTex, clamp(suv, 0.0, 1.0));
    float l = clamp((luma(c.rgb) - 0.5) * mix(0.5, 2.5, p.z) + 0.5, 0.0, 1.0);
    int level = int(floor(l * 9.999));
    vec2 f = fract(g) * 1.2 - 0.1;
    float on = asciiGlyph(level, f);
    vec3 fg = mix(vec3(0.6, 1.0, 0.6), c.rgb * 1.3, p.y);
    vec3 bg = c.rgb * p.w * 0.4;
    return vec4(mix(bg, fg, on), c.a);
}
)glsl"));

    fx.push_back(wide("Night Vision", {"Gain", "Noise", "Scanlines", "Vignette"}, {0.6f, 0.4f, 0.3f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = luma(c.rgb) * mix(1.0, 4.0, p.x);
    l += (hash21(uv * uRes + floor(uTime * 30.0)) - 0.5) * p.y * 0.5;
    l *= 1.0 - p.z * 0.35 * step(0.5, fract(uv.y * uRes.y * 0.5));
    vec2 v = (uv - 0.5) * vec2(uAspect, 1.0);
    l *= 1.0 - p.w * ss(0.3, 0.85, length(v));
    vec3 o = vec3(0.1, 1.0, 0.25) * clamp(l, 0.0, 1.2);
    return vec4(clamp(o, 0.0, 1.0) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Rolling Shutter", {"Amount", "Speed", "Shake", "Beat Push"}, {0.3f, 0.4f, 0.3f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float t = uTime * mix(0.5, 8.0, p.y);
    float shake = (vn(vec2(t, 1.0)) - 0.5) * p.z;
    float push = p.w * exp(-fract(uBeat) * 5.0);
    float skew = (sin(t * 1.3) * 0.5 + shake) * p.x * 0.08 + push * 0.05;
    vec2 q = uv;
    q.x += skew * (uv.y - 0.5) + sin(uv.y * 30.0 + t * 4.0) * p.x * 0.002;
    q.y += shake * 0.01 * p.x;
    return texture(uTex, q);
}
)glsl"));

    fx.push_back(wide("Temperature", {"Warmth", "Tint", "Strength"}, {0.5f, 0.5f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float w = (p.x - 0.5) * 2.0;
    float t = (p.y - 0.5) * 2.0;
    vec3 gain = vec3(1.0 + w * 0.35, 1.0 + w * 0.05 - t * 0.25, 1.0 - w * 0.35);
    gain.r += t * 0.1;
    gain.b += t * 0.1;
    vec3 o = c.rgb * gain;
    return vec4(mix(c.rgb, clamp(o, 0.0, 1.0), p.z), c.a);
}
)glsl"));

    fx.push_back(wide("Pixel Sort", {"Threshold", "Length", "Direction", "Reverse"}, {0.5f, 0.4f, 0.75f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float dirSel = floor(p.z * 3.999);
    vec2 dir = dirSel < 0.5 ? vec2(1.0, 0.0) : (dirSel < 1.5 ? vec2(-1.0, 0.0) : (dirSel < 2.5 ? vec2(0.0, -1.0) : vec2(0.0, 1.0)));
    float len = mix(0.01, 0.4, p.y);
    vec3 best = c.rgb;
    float bl = luma(c.rgb);
    bool brighter = p.w < 0.5;
    if (bl < p.x) {
        return c;
    }
    for (int i = 1; i <= 32; ++i) {
        vec2 q = uv - dir * len * float(i) / 32.0;
        if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) {
            break;
        }
        vec3 s = texture(uTex, q).rgb;
        float l = luma(s);
        if (l < p.x) {
            break;
        }
        if (brighter ? l > bl : l < bl) {
            bl = l;
            best = s;
        }
    }
    return vec4(best, c.a);
}
)glsl"));

    fx.push_back(wide("Haze", {"Amount", "Height", "Colour", "Glow"}, {0.4f, 0.5f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 blur = vec3(0.0);
    for (int i = 0; i < 12; ++i) {
        float a = float(i) * 0.5236;
        blur += texture(uTex, uv + vec2(cos(a), sin(a)) * 0.02 / vec2(uAspect, 1.0)).rgb;
    }
    blur /= 12.0;
    float grad = mix(1.0, ss(1.2, -0.2, uv.y), p.y);
    float n = vn(uv * vec2(uAspect, 1.0) * 3.0 + vec2(uTime * 0.05, 0.0));
    vec3 haze = mix(vec3(0.75, 0.8, 0.9), hc(p.z) * 0.8 + 0.2, 0.5);
    float amt = clamp(p.x * grad * (0.7 + 0.6 * n), 0.0, 1.0);
    vec3 o = mix(c.rgb, haze, amt * 0.7) + blur * p.w * 0.5;
    return vec4(clamp(o, 0.0, 1.0) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Bulge Pinch", {"Amount", "Radius", "Position X", "Position Y", "Beat Push"}, {0.7f, 0.5f, 0.5f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 a = vec2(uAspect, 1.0);
    vec2 centre = vec2(p.z, 1.0 - p.w);
    vec2 d = (uv - centre) * a;
    float r = mix(0.1, 1.0, p.y);
    float len = length(d);
    float k = (p.x - 0.5) * 2.0 + paramAt(4) * exp(-fract(uBeat) * 5.0);
    if (len < r) {
        float t = len / r;
        float f = k > 0.0 ? mix(1.0, ss(0.0, 1.0, t), k) : mix(1.0, 2.0 - ss(0.0, 1.0, t), -k);
        d *= mix(f, 1.0, t * t);
    }
    return texture(uTex, centre + d / a);
}
)glsl"));

    fx.push_back(wide("Watercolour", {"Flow", "Edges", "Paper", "Bleed"}, {0.5f, 0.5f, 0.4f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    vec2 n = vec2(vn(uv * 18.0), vn(uv * 18.0 + 5.3)) - 0.5;
    vec2 q = uv + n * p.w * 0.012;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 8; ++i) {
        float a = float(i) * 0.785;
        acc += texture(uTex, q + vec2(cos(a), sin(a)) * p.x * 0.006).rgb;
    }
    vec3 col = acc / 8.0;
    col = floor(col * 7.0 + 0.5) / 7.0 * 0.6 + col * 0.4;
    vec2 px = 1.5 / uRes;
    float e = abs(luma(texture(uTex, q + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, q - vec2(px.x, 0.0)).rgb));
    e += abs(luma(texture(uTex, q + vec2(0.0, px.y)).rgb) - luma(texture(uTex, q - vec2(0.0, px.y)).rgb));
    col *= 1.0 - clamp(e * 3.0, 0.0, 1.0) * p.y * 0.6;
    float paper = vn(uv * uRes * 0.25) * 0.5 + vn(uv * uRes * 0.06) * 0.5;
    col = mix(col, col * (0.85 + paper * 0.3) + 0.05, p.z);
    col = mix(col, vec3(1.0), 0.06 * p.z);
    return vec4(clamp(col, 0.0, 1.0) * src.a, src.a);
}
)glsl"));

    fx.push_back(wide("Crosshatch", {"Spacing", "Line Width", "Colour", "Paper"}, {0.4f, 0.4f, 0.0f, 1.0f}, R"glsl(
float hatch(float x, float w) {
    float d = abs(fract(x) - 0.5);
    return ss(0.5 - w - 0.06, 0.5 - w, d);
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = luma(c.rgb);
    float sp = mix(4.0, 20.0, p.x);
    vec2 g = uv * uRes;
    float w = mix(0.08, 0.45, p.y) * 0.5;
    float ink = 0.0;
    if (l < 0.8) ink = max(ink, hatch((g.x + g.y) / sp, w));
    if (l < 0.6) ink = max(ink, hatch((g.x - g.y) / sp, w));
    if (l < 0.4) ink = max(ink, hatch(g.x / sp, w));
    if (l < 0.2) ink = max(ink, hatch(g.y / sp, w));
    vec3 paper = mix(c.rgb, vec3(0.96, 0.94, 0.9), p.w);
    vec3 inkCol = mix(vec3(0.05), c.rgb * 0.4, p.z);
    return vec4(mix(paper, inkCol, ink) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Guide Grid", {"Grid", "Safe Area", "Centre", "Circle", "Brightness", "Hue"}, {0.3f, 1.0f, 1.0f, 0.0f, 0.8f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 px = uv * uRes;
    float line = 0.0;
    float n = floor(mix(0.0, 16.0, p.x) + 0.5);
    if (n > 0.5) {
        vec2 g = abs(fract(uv * n + 0.5) - 0.5) * uRes / n;
        line = max(line, 1.0 - ss(0.5, 1.5, min(g.x, g.y)));
    }
    if (p.y > 0.5) {
        for (int i = 0; i < 2; ++i) {
            float m = i == 0 ? 0.05 : 0.1;
            vec2 d = min(uv - m, 1.0 - m - uv) * uRes;
            float edge = min(abs(d.x), abs(d.y));
            bool inside = d.x >= -1.0 && d.y >= -1.0;
            line = max(line, inside ? (1.0 - ss(0.5, 1.5, edge)) * (i == 0 ? 0.8 : 0.5) : 0.0);
        }
    }
    if (p.z > 0.5) {
        vec2 d = abs(px - uRes * 0.5);
        float cross = (d.x < 1.0 && d.y < 24.0) || (d.y < 1.0 && d.x < 24.0) ? 1.0 : 0.0;
        line = max(line, cross);
    }
    if (p.w > 0.5) {
        float r = length((uv - 0.5) * vec2(uAspect, 1.0)) * uRes.y;
        line = max(line, 1.0 - ss(0.5, 1.5, abs(r - uRes.y * 0.45)));
    }
    vec3 col = mix(vec3(1.0), hc(paramAt(5)), 0.6) * paramAt(4);
    return vec4(mix(c.rgb, col, line), max(c.a, line));
}
)glsl"));

    fx.push_back(wide("Letterbox", {"Aspect", "Position", "Softness", "Vertical"}, {0.0f, 0.5f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float sel = floor(p.x * 5.999);
    float target = sel < 0.5 ? 2.39 : (sel < 1.5 ? 2.0 : (sel < 2.5 ? 1.85 : (sel < 3.5 ? 4.0 / 3.0 : (sel < 4.5 ? 1.0 : 9.0 / 16.0))));
    float soft = p.z * 0.05 + 0.0005;
    float m = 1.0;
    if (p.w < 0.5 && target > uAspect) {
        float h = uAspect / target;
        float lo = (1.0 - h) * p.y;
        m = ss(lo - soft, lo, uv.y) * (1.0 - ss(lo + h, lo + h + soft, uv.y));
    } else {
        float w = min(target / uAspect, 1.0);
        float lo = (1.0 - w) * p.y;
        m = ss(lo - soft, lo, uv.x) * (1.0 - ss(lo + w, lo + w + soft, uv.x));
    }
    return vec4(c.rgb * m, c.a);
}
)glsl"));

    fx.push_back(wide("Alpha Outline", {"Width", "Hue", "Brightness", "Only Outline"}, {0.3f, 0.55f, 1.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float w = mix(1.0, 16.0, p.x);
    float grown = s.a;
    for (int i = 0; i < 16; ++i) {
        float a = float(i) * 0.3927;
        vec2 off = vec2(cos(a), sin(a)) * w / uRes;
        grown = max(grown, texture(uTex, uv + off).a);
        grown = max(grown, texture(uTex, uv + off * 0.5).a);
    }
    float ring = clamp(grown - s.a, 0.0, 1.0);
    vec3 col = mix(vec3(1.0), hc(p.y), step(0.001, p.y)) * p.z;
    vec4 line = vec4(col * ring, ring);
    vec4 inner = p.w > 0.5 ? vec4(0.0) : s;
    return inner + line * (1.0 - inner.a);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Alpha Glow", {"Size", "Intensity", "Hue", "Saturation"}, {0.4f, 0.7f, 0.55f, 0.8f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float r = mix(0.005, 0.08, p.x);
    float acc = 0.0;
    float wsum = 0.0;
    for (int i = 0; i < 32; ++i) {
        float fi = float(i) + 0.5;
        float rr = sqrt(fi / 32.0) * r;
        vec2 off = vec2(cos(fi * 2.39996), sin(fi * 2.39996)) * rr / vec2(uAspect, 1.0);
        float w = 1.0 - fi / 33.0;
        acc += texture(uTex, uv + off).a * w;
        wsum += w;
    }
    float g = clamp(acc / wsum * p.y * 2.0, 0.0, 1.0);
    vec3 col = mix(vec3(1.0), hc(p.z), p.w);
    vec4 glow = vec4(col * g, g);
    return s + glow * (1.0 - s.a);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Alpha Feather", {"Softness", "Shrink"}, {0.3f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float r = p.x * 0.02;
    float acc = 0.0;
    for (int i = 0; i < 24; ++i) {
        float fi = float(i) + 0.5;
        float rr = sqrt(fi / 24.0) * r;
        vec2 off = vec2(cos(fi * 2.39996), sin(fi * 2.39996)) * rr / vec2(uAspect, 1.0);
        acc += texture(uTex, uv + off).a;
    }
    float a = acc / 24.0;
    a = clamp((a - p.y * 0.5) / max(1.0 - p.y * 0.5, 0.001), 0.0, 1.0);
    a = min(a, s.a);
    vec3 straight = s.a > 0.001 ? s.rgb / s.a : vec3(0.0);
    return vec4(straight * a, a);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Interlace", {"Lines", "Offset", "Darkness", "Speed"}, {0.5f, 0.3f, 0.4f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float lines = mix(1.0, 6.0, p.x);
    float row = floor(uv.y * uRes.y / lines);
    float field = mod(row + floor(uTime * mix(5.0, 60.0, p.w)), 2.0);
    vec2 q = uv + vec2(field * p.y * 0.02, 0.0);
    vec4 c = texture(uTex, q);
    return vec4(c.rgb * (1.0 - field * p.z), c.a);
}
)glsl"));

    fx.push_back(wide("Wipe Mask", {"Progress", "Shape", "Softness", "Angle", "Beat Sync", "Invert"}, {0.5f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float prog = p.x;
    float sync = paramAt(4);
    if (sync > 0.001) {
        float beats = floor(mix(1.0, 8.0, sync) + 0.5);
        prog = fract(uBeat / beats);
    }
    float shape = floor(p.y * 2.999);
    vec2 a = vec2(uAspect, 1.0);
    vec2 c = (uv - 0.5) * a;
    float soft = p.z * 0.3 + 0.002;
    float v = 0.0;
    if (shape < 0.5) {
        vec2 dir = vec2(cos(p.w * 6.28318), sin(p.w * 6.28318));
        float ext = 0.5 * (abs(dir.x) * uAspect + abs(dir.y));
        float t = dot(c, dir) / max(ext, 0.001) * 0.5 + 0.5;
        v = t;
    } else if (shape < 1.5) {
        v = length(c) / (0.5 * length(a));
    } else {
        v = fract((atan(c.x, c.y) / 6.28318) + 0.5 - p.w);
    }
    float m = 1.0 - ss(prog * (1.0 + soft) - soft, prog * (1.0 + soft), v);
    m = paramAt(5) > 0.5 ? 1.0 - m : m;
    return s * m;
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Cartoon", {"Levels", "Edges", "Edge Width", "Saturation"}, {0.4f, 0.7f, 0.3f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 col = vec3(0.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            col += texture(uTex, uv + vec2(float(x), float(y)) * 1.5 / uRes).rgb;
        }
    }
    col /= 9.0;
    float n = floor(mix(2.0, 10.0, p.x) + 0.5);
    col = floor(col * n + 0.5) / n;
    float l = luma(col);
    col = clamp(vec3(l) + (col - vec3(l)) * mix(1.0, 2.0, p.w), 0.0, 1.0);
    vec2 px = mix(1.0, 3.0, p.z) / uRes;
    float gx = luma(texture(uTex, uv + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(texture(uTex, uv + vec2(0.0, px.y)).rgb) - luma(texture(uTex, uv - vec2(0.0, px.y)).rgb);
    float e = ss(0.08, 0.25, length(vec2(gx, gy)));
    return vec4(col * (1.0 - e * p.y), c.a);
}
)glsl"));

    fx.push_back(wide("Split Flap", {"Columns", "Rows", "Flip Every", "Shading"}, {0.4f, 0.3f, 0.3f, 0.6f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 n = vec2(floor(mix(4.0, 40.0, p.x)), floor(mix(2.0, 24.0, p.y)));
    vec2 cell = floor(uv * n);
    vec2 f = fract(uv * n);
    float every = floor(mix(1.0, 8.0, p.z) + 0.5);
    float phase = fract(uBeat / every) * every - hash21(cell) * 0.6 - cell.x / n.x * 0.4;
    float flip = clamp(phase / 0.35, 0.0, 1.0);
    float sq = abs(cos(flip * PI));
    float top = f.y > 0.5 ? 1.0 : 0.0;
    float y = 0.5 + (f.y - 0.5) / max(sq, 0.02);
    vec4 c = texture(uTex, (cell + vec2(f.x, clamp(y, 0.0, 1.0))) / n);
    float inside = y >= 0.0 && y <= 1.0 ? 1.0 : 0.0;
    float shade = 1.0 - paramAt(3) * (1.0 - sq) * (top > 0.5 ? 0.3 : 0.8);
    float gap = 1.0 - (1.0 - ss(0.0, 0.03, abs(f.y - 0.5))) * 0.6 * paramAt(3);
    float edge = ss(0.0, 0.03, min(f.x, 1.0 - f.x)) * ss(0.0, 0.03, min(f.y, 1.0 - f.y));
    return vec4(c.rgb * shade * gap * mix(1.0, edge, 0.7) * inside, c.a);
}
)glsl"));

    fx.push_back(wide("Edge Blur", {"Amount", "Focus Size", "Shape", "Darken"}, {0.5f, 0.4f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 d = (uv - 0.5) * 2.0;
    float dist = p.z > 0.5 ? max(abs(d.x), abs(d.y)) : length(d * vec2(uAspect, 1.0)) / uAspect;
    float k = ss(p.y, p.y + 0.6, dist);
    float r = k * p.x * 0.03;
    if (r < 0.0004) {
        return c;
    }
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 24; ++i) {
        float fi = float(i) + 0.5;
        float rr = sqrt(fi / 24.0) * r;
        acc += texture(uTex, uv + vec2(cos(fi * 2.39996), sin(fi * 2.39996)) * rr / vec2(uAspect, 1.0)).rgb;
    }
    vec3 o = acc / 24.0 * (1.0 - k * p.w * 0.7);
    return vec4(o, c.a);
}
)glsl"));

    fx.push_back(wide("Reeded Glass", {"Ribs", "Refraction", "Blur", "Highlight", "Angle"}, {0.4f, 0.5f, 0.3f, 0.3f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    c = rot(-paramAt(4) * PI) * c;
    float n = mix(8.0, 120.0, p.x * p.x);
    float f = fract(c.x * n / uAspect);
    float bend = (f - 0.5) * p.y * 0.08;
    vec2 shift = rot(paramAt(4) * PI) * vec2(bend, 0.0) / vec2(uAspect, 1.0);
    vec3 acc = vec3(0.0);
    for (int i = -2; i <= 2; ++i) {
        acc += texture(uTex, uv + shift + vec2(0.0, float(i) * p.z * 0.004)).rgb;
    }
    vec3 col = acc / 5.0;
    col += pow(max(1.0 - abs(f - 0.3) * 2.0, 0.0), 6.0) * p.w * 0.25;
    col *= 0.9 + 0.1 * sin(f * PI);
    float ra = texture(uTex, uv).a;
    return vec4(clamp(col, 0.0, 1.0) * ra, ra);
}
)glsl"));

    fx.push_back(wide("Long Shadow", {"Length", "Angle", "Darkness", "Fade out"}, {0.4f, 0.875f, 0.6f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 s = texture(uTex, uv);
    float ang = p.y * 6.28318;
    vec2 dir = vec2(cos(ang), sin(ang)) / vec2(uAspect, 1.0);
    float len = p.x * 0.4;
    float sh = 0.0;
    for (int i = 1; i <= 48; ++i) {
        float t = float(i) / 48.0;
        float a = texture(uTex, uv - dir * len * t).a;
        sh = max(sh, a * (1.0 - t * p.w));
    }
    sh *= p.z;
    float outA = s.a + sh * (1.0 - s.a);
    return vec4(s.rgb, outA);
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Sparkle", {"Amount", "Threshold", "Size", "Speed", "Hue"}, {0.6f, 0.45f, 0.4f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 a = vec2(uAspect, 1.0);
    float cellSize = mix(0.02, 0.08, p.z);
    vec2 g = uv * a / cellSize;
    vec3 add = vec3(0.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 cell = floor(g) + vec2(float(x), float(y));
            float h = hash21(cell);
            if (h > p.x) {
                continue;
            }
            vec2 pos = cell + vec2(hash21(cell + 3.1), hash21(cell + 7.9));
            vec2 suv = pos * cellSize / a;
            float bright = ss(p.y, 1.0, luma(texture(uTex, clamp(suv, 0.0, 1.0)).rgb));
            float tw = 0.35 + 0.65 * pow(max(sin(uTime * mix(1.0, 8.0, p.w) + h * 40.0), 0.0), 4.0);
            vec2 d = (g - pos) * cellSize / mix(0.01, 0.04, p.z);
            float star = max(0.0, 1.0 - abs(d.x) * 8.0 - abs(d.y) * 0.8) + max(0.0, 1.0 - abs(d.y) * 8.0 - abs(d.x) * 0.8);
            star += exp(-dot(d, d) * 40.0);
            add += mix(vec3(1.0), hc(paramAt(4)), step(0.001, paramAt(4))) * star * tw * bright;
        }
    }
    return vec4(clamp(c.rgb + add, 0.0, 1.0), c.a);
}
)glsl"));

    fx.push_back(wide("Frame", {"Thickness", "Margin", "Roundness", "Hue", "Brightness", "Light Run", "Light Speed"}, {0.2f, 0.1f, 0.3f, 0.0f, 1.0f, 0.5f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 a = vec2(uAspect, 1.0);
    vec2 q = (uv - 0.5) * a;
    vec2 half_ = 0.5 * a - p.y * 0.25;
    float r = p.z * min(half_.x, half_.y);
    vec2 d2 = abs(q) - half_ + r;
    float d = length(max(d2, 0.0)) + min(max(d2.x, d2.y), 0.0) - r;
    float th = p.x * 0.05 + 0.002;
    float px = 1.5 / uRes.y;
    float band = (1.0 - ss(-px, px, d)) * ss(-th - px, -th + px, d);
    float per = fract(atan(q.y, q.x) / 6.28318 + 0.5);
    float run = fract(per - uTime * mix(0.02, 0.5, paramAt(6)));
    float light = pow(1.0 - min(run, 1.0 - run) * 2.0, 24.0) * paramAt(5) * 2.0;
    vec3 base = mix(vec3(1.0), hc(paramAt(3)), step(0.001, paramAt(3))) * paramAt(4);
    vec3 col = base + vec3(light);
    return vec4(mix(c.rgb, clamp(col, 0.0, 1.0), band), c.a);
}
)glsl"));

    fx.push_back(wide("Linear Cloner", {"Count", "Spacing", "Size", "Angle", "Scroll"}, {0.25f, 0.5f, 0.35f, 0.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    int n = int(mix(1.0, 12.0, p.x) + 0.5);
    float size = mix(0.1, 1.0, p.z);
    vec2 a = vec2(uAspect, 1.0);
    vec2 dir = vec2(cos(p.w * 6.28318), sin(p.w * 6.28318));
    float spacing = mix(0.0, 1.2, p.y) * size;
    float scroll = uTime * (paramAt(4) - 0.5) * 0.4;
    vec4 o = vec4(0.0);
    for (int i = 0; i < 12; ++i) {
        if (i >= n) {
            break;
        }
        float k = float(i) - float(n - 1) * 0.5;
        k = mod(k * spacing + scroll + float(n) * spacing * 0.5, max(float(n) * spacing, 0.0001)) - float(n) * spacing * 0.5;
        vec2 centre = dir * k;
        vec2 l = ((uv - 0.5) * a - centre) / size;
        vec2 t = l / a + 0.5;
        if (t.x >= 0.0 && t.x <= 1.0 && t.y >= 0.0 && t.y <= 1.0) {
            vec4 s = texture(uTex, t);
            o = s + o * (1.0 - s.a);
        }
    }
    return o;
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Radial Cloner", {"Count", "Radius", "Size", "Spin", "Face Centre"}, {0.3f, 0.5f, 0.3f, 0.55f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    int n = int(mix(2.0, 16.0, p.x) + 0.5);
    float size = mix(0.08, 0.8, p.z);
    vec2 a = vec2(uAspect, 1.0);
    float radius = mix(0.0, 0.5, p.y);
    float spin = uTime * (p.w - 0.5) * 2.0;
    vec4 o = vec4(0.0);
    for (int i = 0; i < 16; ++i) {
        if (i >= n) {
            break;
        }
        float ang = float(i) / float(n) * 6.28318 + spin;
        vec2 centre = vec2(cos(ang), sin(ang)) * radius;
        vec2 l = ((uv - 0.5) * a - centre) / size;
        if (paramAt(4) > 0.5) {
            l = rot(ang - 1.5708) * l;
        }
        vec2 t = l / a + 0.5;
        if (t.x >= 0.0 && t.x <= 1.0 && t.y >= 0.0 && t.y <= 1.0) {
            vec4 s = texture(uTex, t);
            o = s + o * (1.0 - s.a);
        }
    }
    return o;
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Twist", {"Amount", "Axis", "Speed", "Beat Push"}, {0.6f, 0.0f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 a = vec2(uAspect, 1.0);
    vec2 c = (uv - 0.5) * a;
    float along = p.y > 0.5 ? c.x / uAspect : c.y;
    float k = (p.x - 0.5) * 2.0 * 3.0 + (p.w * exp(-fract(uBeat) * 5.0)) * 2.0;
    float ang = along * k + sin(uTime * (p.z - 0.5) * 2.0) * k * 0.3;
    c = rot(ang) * c;
    return texture(uTex, c / a + 0.5);
}
)glsl"));

    fx.push_back(wide("X-Ray", {"Contrast", "Hue", "Edges", "Mix"}, {0.6f, 0.58f, 0.5f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = 1.0 - luma(c.rgb);
    l = clamp((l - 0.5) * mix(0.8, 2.5, p.x) + 0.5, 0.0, 1.0);
    vec2 px = 1.5 / uRes;
    float gx = luma(texture(uTex, uv + vec2(px.x, 0.0)).rgb) - luma(texture(uTex, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(texture(uTex, uv + vec2(0.0, px.y)).rgb) - luma(texture(uTex, uv - vec2(0.0, px.y)).rgb);
    float e = clamp(length(vec2(gx, gy)) * 4.0, 0.0, 1.0) * p.z;
    vec3 tint = mix(vec3(0.55, 0.8, 1.0), hc(p.y), 0.5);
    vec3 o = tint * l + vec3(e) * 0.8;
    return vec4(mix(c.rgb, clamp(o, 0.0, 1.0), p.w) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Bounce", {"Size", "Speed", "Colour Change", "Trail"}, {0.35f, 0.4f, 1.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float size = mix(0.1, 0.9, p.x);
    vec2 room = vec2(1.0 - size, 1.0 - size);
    vec2 speed = vec2(0.31, 0.23) * mix(0.2, 3.0, p.y);
    vec2 t = uTime * speed + vec2(0.17, 0.61);
    vec2 tri = 1.0 - abs(fract(t) * 2.0 - 1.0);
    vec2 corner = tri * room;
    vec2 local = (uv - corner) / size;
    vec4 c = vec4(0.0);
    if (local.x >= 0.0 && local.x <= 1.0 && local.y >= 0.0 && local.y <= 1.0) {
        c = texture(uTex, local);
        vec2 hits = floor(t * 2.0 + 0.5);
        float hue = fract((hits.x + hits.y) * 0.37);
        if (p.z > 0.5) {
            c.rgb = c.rgb * mix(vec3(1.0), hc(hue) * 1.4, 0.7);
        }
    }
    if (p.w > 0.001 && textureSize(uPrev, 0).x > 1) {
        vec4 prev = texture(uPrev, uv) * fbKeep(mix(0.05, 0.6, p.w));
        c = c + prev * (1.0 - c.a);
    }
    return c;
}
)glsl"));
    fx.back().writesAlpha = true;
    fx.back().usesPrevious = true;

    fx.push_back(wide("Flag Wave", {"Amount", "Waves", "Speed", "Shading", "Pole"}, {0.5f, 0.4f, 0.5f, 0.6f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float k = mix(1.0, 6.0, p.y);
    float t = uTime * mix(0.5, 6.0, p.z);
    float pin = paramAt(4) > 0.5 ? uv.x : 1.0;
    float amp = p.x * 0.05 * pin;
    float w = sin(uv.x * k * 6.28318 - t);
    vec2 q = uv + vec2(0.0, w * amp) + vec2(cos(uv.x * k * 6.28318 - t) * amp * 0.3, 0.0);
    vec4 c = texture(uTex, clamp(q, 0.0, 1.0));
    float inside = step(0.0, q.y) * step(q.y, 1.0);
    float shade = 1.0 + cos(uv.x * k * 6.28318 - t) * p.w * 0.35 * pin;
    return vec4(c.rgb * shade, c.a) * inside;
}
)glsl"));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Flash Guard", {"Max Change", "Max Brightness", "Red Flash Limit"}, {0.3f, 1.0f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec3 col = cur.rgb;
    float lc = luma(col);
    float cap = mix(0.3, 1.0, p.y);
    if (lc > cap) {
        col *= cap / lc;
        lc = cap;
    }
    if (textureSize(uPrev, 0).x <= 1 || uDelta <= 0.0) {
        return vec4(col, cur.a);
    }
    vec3 prev = texture(uPrev, uv).rgb;
    float lp = luma(prev);
    float limit = mix(0.3, 6.0, p.x * p.x) * clamp(uDelta, 0.0, 0.1);
    float target = clamp(lc, lp - limit, lp + limit);
    if (lc > 0.0005) {
        col *= target / lc;
    } else {
        col = prev * (target / max(lp, 0.0005));
    }
    float redPrev = max(prev.r - max(prev.g, prev.b), 0.0);
    float redNow = max(col.r - max(col.g, col.b), 0.0);
    float redLimit = mix(0.05, 1.0, p.z) * clamp(uDelta, 0.0, 0.1) * 10.0;
    if (redNow - redPrev > redLimit) {
        col.r -= (redNow - redPrev - redLimit);
    }
    return vec4(clamp(col, 0.0, 1.0), cur.a);
}
)glsl"));
    fx.back().usesPrevious = true;

    fx.push_back(wide("Displace Map", {"Amount", "Direction", "Scale", "Scroll"}, {0.3f, 0.0f, 0.5f, 0.0f}, R"glsl(
uniform sampler2D uMaskImage;
uniform float uMaskOn;
vec4 effect(vec2 uv, vec4 p) {
    if (uMaskOn < 0.5) {
        return texture(uTex, uv);
    }
    float scale = pow(4.0, p.z * 2.0 - 1.0);
    vec2 q = fract((uv - 0.5) / scale + 0.5 + vec2(uTime * p.w * 0.1, 0.0));
    vec3 m = texture(uMaskImage, vec2(q.x, 1.0 - q.y)).rgb;
    vec2 offset;
    if (p.y < 0.5) {
        offset = (m.rg - 0.5) * 2.0;
    } else {
        float l = luma(m) - 0.5;
        offset = vec2(l, l);
    }
    return texture(uTex, uv + offset * p.x * 0.1);
}
)glsl"));

    fx.push_back(wide("Colour Match", {"Strength", "Contrast Match", "Keep Brightness"}, {0.8f, 0.5f, 0.0f}, R"glsl(
uniform sampler2D uMaskImage;
uniform float uMaskOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uMaskOn < 0.5) {
        return c;
    }
    vec3 meanSrc = vec3(0.0);
    vec3 meanRef = vec3(0.0);
    vec3 sqSrc = vec3(0.0);
    vec3 sqRef = vec3(0.0);
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 5; ++x) {
            vec2 s = (vec2(float(x), float(y)) + 0.5) / 5.0;
            vec3 a = texture(uTex, s).rgb;
            vec3 b = textureLod(uMaskImage, vec2(s.x, 1.0 - s.y), 2.0).rgb;
            meanSrc += a;
            meanRef += b;
            sqSrc += a * a;
            sqRef += b * b;
        }
    }
    meanSrc /= 25.0;
    meanRef /= 25.0;
    vec3 sdSrc = sqrt(max(sqSrc / 25.0 - meanSrc * meanSrc, vec3(0.0001)));
    vec3 sdRef = sqrt(max(sqRef / 25.0 - meanRef * meanRef, vec3(0.0001)));
    vec3 ratio = mix(vec3(1.0), clamp(sdRef / sdSrc, 0.25, 4.0), p.y);
    vec3 o = (c.rgb - meanSrc) * ratio + meanRef;
    if (p.z > 0.5) {
        o *= (luma(c.rgb) + 0.001) / (luma(o) + 0.001);
    }
    return vec4(mix(c.rgb, clamp(o, 0.0, 1.0), p.x) * c.a, c.a);
}
)glsl"));

    fx.push_back(wide("Image Mosaic", {"Tiles", "Tint", "Gap", "Variation"}, {0.4f, 0.8f, 0.1f, 0.3f}, R"glsl(
uniform sampler2D uMaskImage;
uniform float uMaskOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 src = texture(uTex, uv);
    float n = floor(mix(8.0, 80.0, p.x * p.x));
    vec2 grid = vec2(n * uAspect, n);
    vec2 cell = floor(uv * grid);
    vec2 f = fract(uv * grid);
    vec3 avg = texture(uTex, (cell + 0.5) / grid).rgb;
    vec2 g = (f - 0.5) / max(1.0 - p.z * 0.5, 0.2) + 0.5;
    float inside = step(0.0, g.x) * step(g.x, 1.0) * step(0.0, g.y) * step(g.y, 1.0);
    vec2 shift = vec2(hash21(cell), hash21(cell + 3.3)) * p.w * 0.5;
    vec3 img = uMaskOn > 0.5 ? texture(uMaskImage, vec2(fract(g.x * 0.5 + shift.x), 1.0 - fract(g.y * 0.5 + shift.y))).rgb : vec3(luma(avg));
    float l = luma(img);
    vec3 tinted = mix(img, avg * (0.4 + l * 1.2), p.y);
    return vec4(tinted * inside * src.a, src.a);
}
)glsl"));

    fx.push_back(wide("Beat Stutter", {"Grid", "Hold", "Every Bar"}, {0.33f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    if (textureSize(uPrev, 0).x <= 1) {
        return cur;
    }
    float division = exp2(floor(clamp(p.x, 0.0, 1.0) * 3.999));
    float beat = p.z > 0.5 ? uBeat / 4.0 : uBeat;
    float phase = fract(beat * division);
    float hold = clamp(p.y, 0.0, 0.95);
    if (hold > 0.001 && phase >= 1.0 - hold) {
        return texture(uPrev, uv);
    }
    return cur;
}
)glsl"));
    fx.back().usesPrevious = true;
    fx.back().writesAlpha = true;
    fx.push_back(wide("Levels", {"Black", "White", "Gamma", "Out Black", "Out White", "Channel"}, {0.0f, 1.0f, 0.5f, 0.0f, 1.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 s = c.a > 0.0001 ? c.rgb / c.a : vec3(0.0);
    float lo = p.x;
    float hi = max(p.y, lo + 0.001);
    float g = p.z < 0.5 ? mix(0.25, 1.0, p.z * 2.0) : mix(1.0, 4.0, (p.z - 0.5) * 2.0);
    vec3 t = clamp((s - lo) / (hi - lo), 0.0, 1.0);
    t = pow(t, vec3(1.0 / g));
    t = mix(vec3(paramAt(3)), vec3(paramAt(4)), t);
    int channel = int(floor(clamp(paramAt(5), 0.0, 1.0) * 3.999));
    vec3 mask = channel == 0 ? vec3(1.0) : (channel == 1 ? vec3(1.0, 0.0, 0.0) : (channel == 2 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0)));
    s = mix(s, t, mask);
    return vec4(s * c.a, c.a);
}
)glsl"));
    fx.push_back(wide("Exposure", {"Exposure", "Highlights", "Gamma", nullptr}, {0.5f, 0.0f, 0.5f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 s = c.a > 0.0001 ? c.rgb / c.a : vec3(0.0);
    float stops = (p.x - 0.5) * 6.0;
    vec3 e = s * exp2(stops);
    float l = dot(s, vec3(0.2126, 0.7152, 0.0722));
    e += s * smoothstep(0.4, 1.0, l) * p.y * 1.5;
    float g = p.z < 0.5 ? mix(0.5, 1.0, p.z * 2.0) : mix(1.0, 2.0, (p.z - 0.5) * 2.0);
    e = pow(clamp(e, 0.0, 1.0), vec3(1.0 / g));
    return vec4(e * c.a, c.a);
}
)glsl"));
}

}
