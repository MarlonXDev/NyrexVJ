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

void appendRound3EffectsA(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Add Subtract", {"Red", "Green", "Blue", "Mix"}, {0.5f, 0.5f, 0.5f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 o = clamp(c.rgb + (p.xyz - 0.5) * 2.0, 0.0, 1.0);
    return vec4(mix(c.rgb, o, p.w), c.a);
}
)glsl", false));

    fx.push_back(wide("Bendoscope", {"Segments", "Twist", "Rotation", "Zoom", "Spin"}, {0.35f, 0.6f, 0.5f, 0.5f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(c) * mix(0.5, 2.0, p.w);
    float a = atan(c.y, c.x) + (p.z - 0.5) * 6.28318 + uTime * (paramAt(4) - 0.5) * 1.5;
    float n = floor(mix(2.0, 16.0, p.x));
    float seg = 6.28318 / n;
    a = mod(a, seg);
    a = abs(a - seg * 0.5);
    a += (p.y - 0.5) * 6.0 * r * r;
    vec2 q = vec2(cos(a), sin(a)) * r;
    q = q / vec2(uAspect, 1.0) + 0.5;
    return texture(uTex, mrep(q));
}
)glsl", false));

    fx.push_back(wide("Blow", {"Amount", "Direction", "Beat Push"}, {0.3f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float a = (p.x + p.z * uKick * 0.5) * 0.48;
    vec2 q = uv;
    if (p.y < 0.34 || p.y > 0.66) {
        q.x = clamp(q.x, a, 1.0 - a);
    }
    if (p.y >= 0.34) {
        q.y = clamp(q.y, a, 1.0 - a);
    }
    return texture(uTex, q);
}
)glsl", false));

    fx.push_back(wide("Circles", {"Rings", "Gap", "Center X", "Center Y", "Spin"}, {0.35f, 0.25f, 0.5f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - p.zw) * vec2(uAspect, 1.0);
    float r = length(c);
    float n = mix(4.0, 60.0, p.x);
    float ri = (floor(r * n) + 0.5) / n;
    float f = fract(r * n);
    float edge = mix(0.95, 0.35, p.y);
    float line = ss(0.0, 0.08, f) * (1.0 - ss(edge - 0.08, edge, f));
    vec2 dir = r > 0.0001 ? c / r : vec2(1.0, 0.0);
    dir = rot(uTime * paramAt(4) * (mod(floor(r * n), 2.0) * 2.0 - 1.0)) * dir;
    vec2 q = dir * ri / vec2(uAspect, 1.0) + p.zw;
    vec3 col = texture(uTex, clamp(q, 0.0, 1.0)).rgb;
    return vec4(col * line, 1.0);
}
)glsl", false));

    fx.push_back(wide("Colorize", {"Hue", "Saturation", "Mix"}, {0.6f, 0.8f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = luma(c.rgb);
    vec3 t = mix(vec3(0.5), hc(p.x), p.y);
    vec3 col = l < 0.5 ? 2.0 * l * t : 1.0 - 2.0 * (1.0 - l) * (1.0 - t);
    return vec4(mix(c.rgb, col, p.z), c.a);
}
)glsl", false));

    fx.push_back(wide("Colour Pass", {"Hue", "Tolerance", "Softness", "Invert"}, {0.0f, 0.12f, 0.08f, 0.0f}, R"glsl(
vec2 hueSat(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 q = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 r = mix(vec4(q.xyw, c.r), vec4(c.r, q.yzx), step(q.x, c.r));
    float d = r.x - min(r.w, r.y);
    return vec2(abs(r.z + (r.w - r.y) / (6.0 * d + 1e-10)), d / (r.x + 1e-10));
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec2 hs = hueSat(c.rgb);
    float dh = abs(hs.x - p.x);
    dh = min(dh, 1.0 - dh);
    float tol = p.y * 0.5;
    float keep = (1.0 - ss(tol, tol + p.z * 0.3 + 0.001, dh)) * ss(0.05, 0.2, hs.y);
    if (p.w > 0.5) {
        keep = 1.0 - keep;
    }
    return vec4(mix(vec3(luma(c.rgb)), c.rgb, keep), c.a);
}
)glsl", false));

    fx.push_back(wide("Cube Tiles", {"Count", "Zoom", "Tilt X", "Tilt Y", "Spin", "Beat Shuffle"}, {0.25f, 0.5f, 0.55f, 0.6f, 0.25f, 0.0f}, R"glsl(
vec2 r2(vec2 v, float a) {
    float c = cos(a);
    float s = sin(a);
    return vec2(c * v.x - s * v.y, s * v.x + c * v.y);
}

vec3 turn(vec3 v, vec3 ang) {
    v.yz = r2(v.yz, ang.x);
    v.xz = r2(v.xz, ang.y);
    v.xy = r2(v.xy, ang.z);
    return v;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    vec3 ang = vec3((p.z - 0.5) * 3.2, (p.w - 0.5) * 3.2 + uTime * (paramAt(4) - 0.5) * 1.6, uTime * 0.07);
    vec3 ro = turn(vec3(0.0, 0.0, mix(5.0, 2.4, p.y)), ang);
    vec3 rd = turn(normalize(vec3(c, -1.5)), ang);
    vec3 inv = 1.0 / (rd + vec3(1e-6));
    vec3 t0 = (-1.0 - ro) * inv;
    vec3 t1 = (1.0 - ro) * inv;
    vec3 tmin = min(t0, t1);
    vec3 tmax = max(t0, t1);
    float tn = max(max(tmin.x, tmin.y), tmin.z);
    float tf = min(min(tmax.x, tmax.y), tmax.z);
    if (tf < max(tn, 0.0)) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    vec3 h = ro + rd * tn;
    vec3 a = abs(h);
    vec2 f;
    vec3 n;
    float face;
    if (a.x >= a.y && a.x >= a.z) {
        f = h.zy * vec2(sign(h.x), 1.0);
        n = vec3(sign(h.x), 0.0, 0.0);
        face = 1.0 + step(0.0, h.x);
    } else if (a.y >= a.z) {
        f = h.xz * vec2(1.0, sign(h.y));
        n = vec3(0.0, sign(h.y), 0.0);
        face = 3.0 + step(0.0, h.y);
    } else {
        f = h.xy * vec2(-sign(h.z), 1.0);
        n = vec3(0.0, 0.0, sign(h.z));
        face = 5.0 + step(0.0, h.z);
    }
    f = f * 0.5 + 0.5;
    float cnt = floor(mix(1.0, 6.0, p.x));
    vec2 cell = floor(f * cnt);
    vec2 local = fract(f * cnt);
    float sh = paramAt(5);
    if (sh > 0.001) {
        float k = hash21(cell + face * 7.13 + floor(uBeat));
        if (k < sh) {
            local = k < sh * 0.5 ? vec2(1.0 - local.x, local.y) : vec2(local.x, 1.0 - local.y);
        }
    }
    vec3 col = texture(uTex, local).rgb;
    vec3 ln = normalize(vec3(0.4, 0.7, 0.6));
    float lit = 0.55 + 0.45 * max(dot(n, turn(ln, ang)), 0.0);
    float border = ss(0.0, 0.02, min(min(local.x, local.y), min(1.0 - local.x, 1.0 - local.y)));
    return vec4(col * lit * mix(0.35, 1.0, border), 1.0);
}
)glsl", true));

    fx.push_back(wide("Delay RGB", {"Red", "Green", "Blue", "Mix"}, {0.0f, 0.3f, 0.6f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec3 prev = texture(uPrev, uv).rgb;
    vec3 k = vec3(fbKeep(p.x * 1.2), fbKeep(p.y * 1.2), fbKeep(p.z * 1.2)) * step(vec3(0.001), p.xyz);
    vec3 o = mix(cur.rgb, prev, k);
    o = (k.r + k.g + k.b) > 0.0 ? fbRound(o) : o;
    return vec4(mix(cur.rgb, o, p.w), cur.a);
}
)glsl", false));
    fx.back().usesPrevious = true;

    fx.push_back(wide("Drop Shadow", {"Distance", "Angle", "Softness", "Darkness"}, {0.3f, 0.625f, 0.4f, 0.75f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float ang = p.y * 6.28318;
    vec2 off = vec2(cos(ang), sin(ang)) * p.x * 0.08 / vec2(uAspect, 1.0);
    float soft = p.z * 0.03;
    float a = 0.0;
    for (int i = -2; i <= 2; ++i) {
        for (int j = -2; j <= 2; ++j) {
            a += texture(uTex, uv - off + vec2(float(i), float(j)) * soft * 0.5 / vec2(uAspect, 1.0)).a;
        }
    }
    float sh = a / 25.0 * p.w;
    float outA = c.a + sh * (1.0 - c.a);
    vec3 rgb = c.rgb * c.a / max(outA, 0.0001);
    return vec4(rgb, outA);
}
)glsl", false));
    fx.back().writesAlpha = true;

    fx.push_back(wide("Fragment", {"Copies", "Radius", "Size", "Tilt", "Spin"}, {0.4f, 0.5f, 0.4f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    int n = int(mix(3.0, 16.0, p.x));
    float best = -10.0;
    vec3 col = vec3(0.0);
    for (int k = 0; k < 16; ++k) {
        if (k >= n) {
            break;
        }
        float a = float(k) / float(n) * 6.28318 + uTime * (paramAt(4) - 0.5) * 1.5;
        float depth = sin(a);
        vec2 pos = vec2(cos(a) * mix(0.1, 0.7, p.y), depth * mix(0.05, 0.4, p.w));
        float s = mix(0.12, 0.6, p.z) * (1.0 + 0.35 * depth);
        vec2 l = (c - pos) / s;
        l.x /= uAspect;
        if (abs(l.x) < 0.5 && abs(l.y) < 0.5 && depth > best) {
            best = depth;
            col = texture(uTex, l + 0.5).rgb * (0.65 + 0.35 * (depth * 0.5 + 0.5));
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Freeze", {"Amount", "Block Size", "Rate"}, {1.0f, 0.0f, 0.25f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec4 prev = texture(uPrev, uv);
    float n = p.y < 0.01 ? 1.0 : floor(mix(2.0, 24.0, p.y));
    vec2 cell = floor(uv * vec2(n * uAspect, n));
    float stepBeats = exp2(floor(mix(4.0, -1.0, p.z)));
    float k = p.y < 0.01 ? 0.0 : hash21(cell + floor(uBeat / stepBeats) * 1.37);
    bool frozen = p.x > 0.999 || k < p.x;
    return frozen ? prev : cur;
}
)glsl", false));
    fx.back().usesPrevious = true;

    fx.push_back(wide("Goo", {"Strength", "Speed", "Size", "Detail"}, {0.35f, 0.35f, 0.4f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = uv * vec2(uAspect, 1.0) * mix(1.5, 8.0, p.z);
    float t = uTime * mix(0.05, 1.5, p.y);
    vec2 w = vec2(vn(q + vec2(t, 0.0)), vn(q + vec2(5.2, 1.3) - t)) - 0.5;
    w += (vec2(vn(q * 2.3 + vec2(0.0, t * 1.3)), vn(q * 2.1 + vec2(t, 2.0))) - 0.5) * p.w;
    w += (vec2(vn(q * 4.7 - t), vn(q * 4.3 + t)) - 0.5) * p.w * p.w * 0.5;
    float s = p.x * 0.12 * (1.0 + p.x * p.x * 8.0);
    return texture(uTex, mrep(uv + w * s));
}
)glsl", false));

    fx.push_back(wide("Heat", {"Contrast", "Offset", "Mix"}, {0.6f, 0.6f, 1.0f}, R"glsl(
vec3 heatRamp(float t) {
    t = clamp(t, 0.0, 1.0);
    vec3 a = mix(vec3(0.0, 0.0, 0.05), vec3(0.15, 0.0, 0.45), ss(0.0, 0.2, t));
    a = mix(a, vec3(0.75, 0.0, 0.5), ss(0.2, 0.4, t));
    a = mix(a, vec3(1.0, 0.25, 0.0), ss(0.4, 0.6, t));
    a = mix(a, vec3(1.0, 0.8, 0.0), ss(0.6, 0.8, t));
    return mix(a, vec3(1.0), ss(0.8, 1.0, t));
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 px = 1.5 / uRes;
    vec3 c = texture(uTex, uv).rgb * 0.4;
    c += texture(uTex, uv + vec2(px.x, 0.0)).rgb * 0.15 + texture(uTex, uv - vec2(px.x, 0.0)).rgb * 0.15;
    c += texture(uTex, uv + vec2(0.0, px.y)).rgb * 0.15 + texture(uTex, uv - vec2(0.0, px.y)).rgb * 0.15;
    float l = (luma(c) - 0.5) * mix(0.5, 3.0, p.x) + 0.5 + (p.y - 0.5);
    vec4 o = texture(uTex, uv);
    return vec4(mix(o.rgb, heatRamp(l), p.z), o.a);
}
)glsl", false));

    fx.push_back(wide("Iterate", {"Copies", "Zoom", "Rotate", "Position X", "Position Y", "Fade out"}, {0.4f, 0.4f, 0.55f, 0.5f, 0.5f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    int n = int(mix(2.0, 12.0, p.x));
    vec3 col = vec3(0.0);
    for (int k = 11; k >= 0; --k) {
        if (k >= n) {
            continue;
        }
        float fk = float(k);
        float s = pow(mix(0.97, 0.6, p.y), fk);
        vec2 off = vec2(paramAt(3) - 0.5, paramAt(4) - 0.5) * 0.35 * fk;
        vec2 l = rot((p.z - 0.5) * 0.8 * fk + sin(uTime * 0.4) * 0.05 * fk) * (c - off * s) / s;
        l.x /= uAspect;
        if (abs(l.x) < 0.5 && abs(l.y) < 0.5) {
            float o = pow(1.0 - paramAt(5) * 0.9, fk);
            col = mix(col, texture(uTex, l + 0.5).rgb, o);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Snow", {"Density", "Size", "Speed", "Keep Image", "Sway"}, {0.5f, 0.4f, 0.35f, 0.15f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec3 col = texture(uTex, uv).rgb * p.w;
    vec2 a = vec2(uAspect, 1.0);
    for (int L = 0; L < 3; ++L) {
        float fl = float(L);
        float n = mix(14.0, 60.0, p.x) * (1.0 + fl * 0.6);
        float fall = uTime * mix(0.02, 0.4, p.z) * (1.0 + fl * 0.35);
        vec2 q = uv * a * n + vec2(0.0, fall * n);
        vec2 cell = floor(q);
        float h = hash21(cell + fl * 31.7);
        vec2 off = vec2(hash21(cell + 3.1), hash21(cell + 7.9)) * 0.6 + 0.2;
        off.x += sin(uTime * (0.8 + h) + h * 6.28) * 0.2 * paramAt(4);
        float r = mix(0.12, 0.45, p.y) * (0.6 + h * 0.6);
        float d = length(fract(q) - off);
        float flake = (1.0 - ss(r * 0.5, r, d)) * step(0.35, h);
        vec2 centre = (cell + off - vec2(0.0, fall * n)) / n / a;
        col = mix(col, texture(uTex, clamp(centre, 0.0, 1.0)).rgb * 1.2 + 0.08, flake);
    }
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Static", {"Amount", "Size", "Roll", "Mono"}, {0.6f, 0.1f, 0.3f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float sz = mix(1.0, 8.0, p.y);
    vec2 g = floor(gl_FragCoord.xy / sz);
    float f = floor(uTime * 30.0);
    vec3 nz = vec3(hash21(g + f * vec2(13.1, 7.7)), hash21(g + f * vec2(3.3, 17.1) + 2.0), hash21(g + f * vec2(9.7, 5.3) + 5.0));
    nz = mix(nz, vec3(nz.x), p.w);
    float bar = ss(0.0, 0.08, abs(fract(uv.y + uTime * 0.25) - 0.5) - 0.38) * p.z;
    vec3 o = mix(c.rgb, nz, p.x) * (1.0 - bar * 0.5);
    return vec4(o, c.a);
}
)glsl", false));

    fx.push_back(wide("Stop Motion", {"Rate", "Beat Sync", "Jitter"}, {0.3f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec4 prev = texture(uPrev, uv);
    float now;
    float before;
    if (p.y > 0.5) {
        float div = exp2(floor(mix(-1.0, 3.0, p.x)));
        now = floor(uBeat * div);
        before = floor(max(uBeat - uDelta * 4.0, 0.0) * div);
    } else {
        float fps = mix(1.0, 24.0, p.x * p.x);
        now = floor(uTime * fps);
        before = floor((uTime - uDelta) * fps);
    }
    bool take = now != before;
    if (take && p.z > 0.001 && hash21(vec2(now, 1.7)) < p.z * 0.6) {
        take = false;
    }
    return take ? cur : prev;
}
)glsl", false));
    fx.back().usesPrevious = true;

    fx.push_back(wide("Suckr", {"Strength", "Radius", "Center X", "Center Y", "Twist", "Beat Pulse"}, {0.5f, 0.6f, 0.5f, 0.5f, 0.3f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - p.zw) * vec2(uAspect, 1.0);
    float r = length(c);
    float R = mix(0.15, 1.2, p.y);
    float f = 1.0 - ss(0.0, R, r);
    float s = (p.x + uKick * paramAt(5) * 0.5) * (0.6 + 0.4 * sin(uTime * 0.7));
    vec2 q = c * (1.0 + s * 3.0 * f * f);
    q = rot((paramAt(4) - 0.5) * 6.0 * f * f) * q;
    return texture(uTex, mrep(q / vec2(uAspect, 1.0) + p.zw));
}
)glsl", false));

    fx.push_back(wide("Pixel High Pass", {"Red", "Green", "Blue", "Gain", "Mix"}, {0.2f, 0.4f, 0.6f, 0.4f, 1.0f}, R"glsl(
float blurChan(vec2 uv, float radius, int ch) {
    vec2 px = radius / uRes;
    float s = 0.0;
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) {
            s += texture(uTex, uv + vec2(float(i), float(j)) * px)[ch];
        }
    }
    return s / 9.0;
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    vec3 b = vec3(blurChan(uv, mix(1.0, 12.0, p.x), 0), blurChan(uv, mix(1.0, 12.0, p.y), 1), blurChan(uv, mix(1.0, 12.0, p.z), 2));
    vec3 hp = clamp(0.5 + (c.rgb - b) * mix(1.0, 12.0, p.w), 0.0, 1.0);
    return vec4(mix(c.rgb, hp, paramAt(4)), c.a);
}
)glsl", false));

    fx.push_back(wide("Kuwahara", {"Size", "Mix"}, {0.2f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = mix(1.0, 3.5, p.x) / uRes;
    vec3 m0 = vec3(0.0);
    vec3 m1 = vec3(0.0);
    vec3 m2 = vec3(0.0);
    vec3 m3 = vec3(0.0);
    vec3 s0 = vec3(0.0);
    vec3 s1 = vec3(0.0);
    vec3 s2 = vec3(0.0);
    vec3 s3 = vec3(0.0);
    for (int j = 0; j <= 4; ++j) {
        for (int i = 0; i <= 4; ++i) {
            vec2 o = vec2(float(i), float(j)) * px;
            vec3 a = texture(uTex, uv + vec2(-o.x, -o.y)).rgb;
            vec3 b = texture(uTex, uv + vec2(o.x, -o.y)).rgb;
            vec3 c = texture(uTex, uv + vec2(o.x, o.y)).rgb;
            vec3 d = texture(uTex, uv + vec2(-o.x, o.y)).rgb;
            m0 += a;
            s0 += a * a;
            m1 += b;
            s1 += b * b;
            m2 += c;
            s2 += c * c;
            m3 += d;
            s3 += d * d;
        }
    }
    float n = 25.0;
    m0 /= n;
    m1 /= n;
    m2 /= n;
    m3 /= n;
    float v0 = dot(abs(s0 / n - m0 * m0), vec3(1.0));
    float v1 = dot(abs(s1 / n - m1 * m1), vec3(1.0));
    float v2 = dot(abs(s2 / n - m2 * m2), vec3(1.0));
    float v3 = dot(abs(s3 / n - m3 * m3), vec3(1.0));
    vec3 o = m0;
    float v = v0;
    if (v1 < v) {
        v = v1;
        o = m1;
    }
    if (v2 < v) {
        v = v2;
        o = m2;
    }
    if (v3 < v) {
        o = m3;
    }
    vec4 src = texture(uTex, uv);
    return vec4(mix(src.rgb, o, p.y), src.a);
}
)glsl", false));

    fx.push_back(wide("Dilate", {"Size", "Mode", "Mix"}, {0.3f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 px = mix(1.0, 4.0, p.x) / uRes;
    vec4 src = texture(uTex, uv);
    vec3 best = src.rgb;
    float bl = luma(best);
    bool erode = p.y > 0.5;
    for (int j = -2; j <= 2; ++j) {
        for (int i = -2; i <= 2; ++i) {
            if (i * i + j * j > 5) {
                continue;
            }
            vec3 c = texture(uTex, uv + vec2(float(i), float(j)) * px).rgb;
            float l = luma(c);
            if ((!erode && l > bl) || (erode && l < bl)) {
                bl = l;
                best = c;
            }
        }
    }
    return vec4(mix(src.rgb, best, p.z), src.a);
}
)glsl", false));

    fx.push_back(wide("Grid Cloner", {"Count", "Gap", "Zoom", "Rotation", "Offset", "Beat Shuffle"}, {0.25f, 0.1f, 0.5f, 0.5f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(1.0, 12.0, p.x));
    vec2 q = uv * n;
    q.x += mod(floor(q.y), 2.0) * paramAt(4) * 0.5;
    vec2 cell = floor(q);
    vec2 l = fract(q) - 0.5;
    l /= max(1.0 - p.y * 0.8, 0.05);
    l = rot((p.w - 0.5) * 6.28318) * (l * vec2(uAspect, 1.0)) / vec2(uAspect, 1.0);
    l /= mix(0.4, 1.6, p.z);
    float sh = paramAt(5);
    if (sh > 0.001 && hash21(cell + floor(uBeat) * 0.71) < sh) {
        l.x = -l.x;
    }
    if (abs(l.x) > 0.5 || abs(l.y) > 0.5) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    return vec4(texture(uTex, l + 0.5).rgb, 1.0);
}
)glsl", false));

    fx.push_back(wide("SearchLight", {"Count", "Size", "Speed", "Darkness", "Softness", "Tint"}, {0.3f, 0.35f, 0.35f, 0.8f, 0.4f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    int n = int(mix(1.0, 6.0, p.x));
    float light = 0.0;
    vec2 a = vec2(uAspect, 1.0);
    float t = uTime * mix(0.05, 1.2, p.z);
    for (int i = 0; i < 6; ++i) {
        if (i >= n) {
            break;
        }
        float fi = float(i);
        vec2 pos = 0.5 + vec2(0.42 * sin(t * (0.7 + fi * 0.31) + fi * 2.1), 0.38 * cos(t * (0.5 + fi * 0.23) + fi * 1.3));
        float r = mix(0.06, 0.4, p.y);
        float d = length((uv - pos) * a);
        light += 1.0 - ss(r * (1.0 - paramAt(4) * 0.9), r, d);
    }
    light = clamp(light, 0.0, 1.0);
    vec3 tint = mix(vec3(1.0), hc(paramAt(5)) * 1.3, step(0.001, paramAt(5)));
    vec3 o = c.rgb * mix(1.0 - p.w, 1.0, light) * mix(vec3(1.0), tint, light);
    return vec4(o, c.a);
}
)glsl", false));

    fx.push_back(wide("Warp Stars", {"Speed", "Density", "Zoom", "Mix", "Kick Pulse"}, {0.5f, 0.5f, 0.4f, 1.0f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    vec3 img = vec3(0.0);
    float z = p.z * 0.25 * (1.0 + uKick * paramAt(4));
    for (int i = 0; i < 12; ++i) {
        float k = float(i) / 11.0;
        img += texture(uTex, (c * (1.0 - z * k)) / vec2(uAspect, 1.0) + 0.5).rgb;
    }
    img /= 12.0;
    float r = length(c);
    float a = atan(c.y, c.x);
    float bins = mix(60.0, 260.0, p.y);
    float b = floor((a / 6.28318 + 0.5) * bins);
    float h = hash21(vec2(b, 3.7));
    float rs = fract(h * 7.3 + uTime * mix(0.1, 1.5, p.x) * (0.5 + h));
    rs = rs * rs * 1.2;
    float len = 0.04 + rs * 0.25;
    float streak = ss(rs - len, rs, r) * (1.0 - ss(rs, rs + 0.01, r)) * step(0.55, h);
    float w = 1.0 - ss(0.0, 0.6, abs(fract((a / 6.28318 + 0.5) * bins) - 0.5) * 2.0);
    vec3 star = vec3(0.8, 0.9, 1.0) * streak * w * 1.5;
    vec3 o = img + star;
    vec4 src = texture(uTex, uv);
    return vec4(mix(src.rgb, o, p.w), src.a);
}
)glsl", false));

    fx.push_back(wide("UV Offset", {"Position X", "Position Y", "Channel", "Amount"}, {0.5f, 0.5f, 0.0f, 1.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 off = (p.xy - 0.5) * 2.0;
    int ch = int(floor(p.z * 4.99));
    if (ch > 0) {
        vec3 s = texture(uTex, uv).rgb;
        float v = ch == 1 ? s.r : (ch == 2 ? s.g : (ch == 3 ? s.b : luma(s)));
        off *= v;
    }
    return texture(uTex, fract(uv + off * p.w));
}
)glsl", false));

    fx.push_back(wide("Slice Delay", {"Slices", "Decay", "Direction"}, {0.3f, 0.5f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec4 cur = texture(uTex, uv);
    vec3 prev = texture(uPrev, uv).rgb;
    float n = floor(mix(2.0, 24.0, p.x));
    float along = p.z > 0.5 ? uv.y : uv.x;
    float k = floor(along * n) / max(n - 1.0, 1.0);
    float keep = k > 0.0 ? fbKeep(p.y * 1.5 * k) : 0.0;
    vec3 o = mix(cur.rgb, prev, keep);
    o = keep > 0.0 ? fbRound(o) : o;
    return vec4(o, cur.a);
}
)glsl", false));
    fx.back().usesPrevious = true;
}

}
