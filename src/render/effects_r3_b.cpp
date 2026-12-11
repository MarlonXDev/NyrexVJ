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

void appendRound3EffectsB(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Depth Field", {"Mode", "Distance", "Thickness", "Darkness", "Glow", "Hue", "Invert"}, {0.0f, 0.5f, 0.15f, 0.7f, 0.6f, 0.55f, 0.0f}, R"glsl(
uniform sampler2D uDepth;
uniform float uDepthOn;
vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    if (uDepthOn < 0.5) {
        return c;
    }
    float d = texture(uDepth, uv).r;
    float hw = max(p.z * 0.25, 0.005);
    float inside = 1.0 - ss(hw, hw + 0.03, abs(d - p.y));
    if (paramAt(6) > 0.5) {
        inside = 1.0 - inside;
    }
    if (p.x < 0.5) {
        vec3 ghost = vec3(luma(c.rgb)) * (1.0 - p.w);
        return vec4(mix(ghost, c.rgb, inside), c.a);
    }
    vec3 back = c.rgb * (1.0 - p.w) * 0.6;
    vec3 glow = hc(paramAt(5)) * paramAt(4) * 1.5;
    float edge = (1.0 - ss(0.0, 0.03, abs(abs(d - p.y) - hw))) * paramAt(4);
    vec3 slab = mix(c.rgb, c.rgb + glow * 0.5, 0.6);
    return vec4(mix(back, slab, inside) + glow * edge, c.a);
}
)glsl", false));

    fx.push_back(wide("Recolour", {"Palette", "Cycle", "Speed", "Contrast", "Mix"}, {0.0f, 0.0f, 0.2f, 0.5f, 1.0f}, R"glsl(
vec3 paletteAt(int k, float t) {
    t = fract(t);
    if (k == 0) {
        return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.33, 0.67)));
    }
    if (k == 1) {
        return mix(mix(vec3(0.05, 0.0, 0.15), vec3(1.0, 0.1, 0.55), ss(0.0, 0.5, t)), vec3(1.0, 0.85, 0.2), ss(0.5, 1.0, t));
    }
    if (k == 2) {
        return mix(mix(vec3(0.0, 0.05, 0.12), vec3(0.0, 0.75, 0.85), ss(0.0, 0.6, t)), vec3(0.85, 1.0, 1.0), ss(0.6, 1.0, t));
    }
    if (k == 3) {
        return mix(mix(vec3(0.02, 0.1, 0.02), vec3(0.2, 0.9, 0.2), ss(0.0, 0.6, t)), vec3(0.95, 1.0, 0.6), ss(0.6, 1.0, t));
    }
    if (k == 4) {
        return mix(mix(vec3(0.1, 0.0, 0.0), vec3(0.95, 0.3, 0.0), ss(0.0, 0.5, t)), vec3(1.0, 0.95, 0.75), ss(0.5, 1.0, t));
    }
    if (k == 5) {
        return mix(vec3(0.15, 0.0, 0.35), vec3(0.0, 1.0, 0.9), t);
    }
    if (k == 6) {
        return t < 0.5 ? mix(vec3(0.0), vec3(1.0, 0.0, 0.6), t * 2.0) : mix(vec3(1.0, 0.0, 0.6), vec3(0.0, 0.9, 1.0), t * 2.0 - 1.0);
    }
    return vec3(step(0.5, fract(t * 4.0)));
}

vec4 effect(vec2 uv, vec4 p) {
    vec4 c = texture(uTex, uv);
    float l = clamp((luma(c.rgb) - 0.5) * mix(0.5, 2.5, p.w) + 0.5, 0.0, 1.0);
    int k = int(floor(p.x * 7.99));
    float shift = p.y + uTime * (p.z - 0.5) * 0.6;
    vec3 col = paletteAt(k, l + shift);
    return vec4(mix(c.rgb, col, paramAt(4)), c.a);
}
)glsl", false));

    fx.push_back(wide("Point Grid", {"Density", "Size", "Depth", "Tilt", "Spin", "Keep Image"}, {0.45f, 0.6f, 0.5f, 0.55f, 0.15f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float tilt = (p.w - 0.5) * 1.4;
    float spin = sin(uTime * 0.35) * paramAt(4) * 0.9;
    vec3 ro = vec3(0.0, 0.0, -2.2);
    vec3 rd = normalize(vec3(c, 1.4));
    rd.yz = rot(tilt) * rd.yz;
    ro.yz = rot(tilt) * ro.yz;
    rd.xz = rot(spin) * rd.xz;
    ro.xz = rot(spin) * ro.xz;
    float n = floor(mix(16.0, 72.0, p.x));
    vec3 col = texture(uTex, uv).rgb * paramAt(5);
    float bestT = 1e9;
    for (int layer = 0; layer < 6; ++layer) {
        float zPlane = (float(layer) / 5.0 - 0.5) * p.z * 1.2;
        if (abs(rd.z) < 1e-4) {
            continue;
        }
        float t = (zPlane - ro.z) / rd.z;
        if (t <= 0.0 || t > bestT) {
            continue;
        }
        vec3 h = ro + rd * t;
        vec2 q = h.xy / vec2(uAspect, 1.0) + 0.5;
        if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) {
            continue;
        }
        vec2 g = q * vec2(n * uAspect, n);
        vec2 cell = floor(g);
        vec2 centre = (cell + 0.5) / vec2(n * uAspect, n);
        vec3 s = texture(uTex, centre).rgb;
        float l = luma(s);
        float wanted = (l - 0.5) * p.z * 1.2;
        if (abs(wanted - zPlane) > p.z * 0.6 / 5.0 + 0.001) {
            continue;
        }
        float r = length(fract(g) - 0.5);
        float blob = 1.0 - ss(0.32 * p.y, 0.48 * p.y, r);
        if (blob > 0.01) {
            col = mix(col, s * (0.7 + 0.5 * l), blob);
            bestT = t;
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Luma Waves", {"Height", "Lines", "Tilt", "Thickness", "Keep Image", "Speed"}, {0.75f, 0.35f, 0.6f, 0.45f, 0.0f, 0.0f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float lines = floor(mix(12.0, 80.0, p.y));
    float tilt = mix(0.0, 0.9, p.z);
    vec3 col = texture(uTex, uv).rgb * paramAt(4);
    float scroll = uTime * paramAt(5) * 0.2;
    float covered = -1.0;
    for (int i = 0; i < 80; ++i) {
        if (float(i) >= lines) {
            break;
        }
        float row = (float(i) + 0.5) / lines;
        float baseY = mix(0.06, 0.94, row) * (1.0 - tilt * 0.35) + tilt * 0.1;
        float srcY = fract(row + scroll);
        vec3 s = texture(uTex, vec2(uv.x, srcY)).rgb;
        float l = luma(s);
        float y = baseY + l * p.x * 0.45 * (1.0 - tilt * 0.3);
        float w = mix(0.0015, 0.006, p.w);
        float line = 1.0 - ss(w, w * 2.0, abs(uv.y - y));
        if (uv.y < y && uv.y > covered) {
            col *= 0.0;
            covered = y;
        }
        col = max(col, s * line * 1.4);
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Pixels In Space", {"Size", "Height", "Tilt", "Spin", "Light Angle", "Gap"}, {0.35f, 0.5f, 0.6f, 0.2f, 0.3f, 0.15f}, R"glsl(
vec2 boxHit(vec3 ro, vec3 rd, vec3 lo, vec3 hi) {
    vec3 inv = 1.0 / (rd + vec3(1e-6));
    vec3 t0 = (lo - ro) * inv;
    vec3 t1 = (hi - ro) * inv;
    vec3 tn = min(t0, t1);
    vec3 tf = max(t0, t1);
    return vec2(max(max(tn.x, tn.y), tn.z), min(min(tf.x, tf.y), tf.z));
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 c = (uv - 0.5) * vec2(uAspect, 1.0);
    float tilt = mix(0.15, 1.1, p.z);
    float spin = uTime * (p.w - 0.5) * 0.5;
    vec3 ro = vec3(0.0, 2.4 * sin(tilt), -2.4 * cos(tilt));
    ro.xz = rot(spin) * ro.xz;
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * c.x + up * c.y);
    float n = floor(mix(10.0, 48.0, 1.0 - p.x));
    vec2 halfSize = vec2(uAspect, 1.0) * 0.5;
    float cellW = 1.0 / n;
    if (abs(rd.y) < 1e-4) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    float tTop = (p.y * 0.4 - ro.y) / rd.y;
    float tBottom = (0.0 - ro.y) / rd.y;
    float t = max(min(tTop, tBottom), 0.0);
    float tEnd = max(tTop, tBottom);
    vec3 col = vec3(0.0);
    for (int i = 0; i < 64; ++i) {
        if (t > tEnd + 0.01) {
            break;
        }
        vec3 h = ro + rd * (t + 0.0005);
        vec2 q = h.xz / (2.0 * halfSize) + 0.5;
        if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) {
            vec2 b = boxHit(ro, rd, vec3(-halfSize.x, -1.0, -halfSize.y), vec3(halfSize.x, 1.0, halfSize.y));
            if (b.x > t + 0.0005 && b.x < b.y) {
                t = b.x;
                continue;
            }
            break;
        }
        vec2 cell = floor(q * vec2(n * uAspect, n));
        vec2 cellLo = cell / vec2(n * uAspect, n);
        vec2 cellHi = (cell + 1.0) / vec2(n * uAspect, n);
        vec2 gap = (cellHi - cellLo) * paramAt(5) * 0.4;
        vec3 s = texture(uTex, vec2((cell.x + 0.5) / (n * uAspect), (cell.y + 0.5) / n)).rgb;
        float height = 0.01 + luma(s) * p.y * 0.4;
        vec3 lo = vec3((cellLo.x + gap.x - 0.5) * 2.0 * halfSize.x, 0.0, (cellLo.y + gap.y - 0.5) * 2.0 * halfSize.y);
        vec3 hi = vec3((cellHi.x - gap.x - 0.5) * 2.0 * halfSize.x, height, (cellHi.y - gap.y - 0.5) * 2.0 * halfSize.y);
        vec2 b = boxHit(ro, rd, lo, hi);
        if (b.x < b.y && b.y > 0.0) {
            vec3 hp = ro + rd * b.x;
            vec3 nrm = vec3(0.0, 1.0, 0.0);
            vec3 e = min(abs(hp - lo), abs(hp - hi));
            if (e.x < e.y && e.x < e.z) {
                nrm = vec3(sign(hp.x - (lo.x + hi.x) * 0.5), 0.0, 0.0);
            } else if (e.z < e.y) {
                nrm = vec3(0.0, 0.0, sign(hp.z - (lo.z + hi.z) * 0.5));
            }
            float a = paramAt(4) * 6.28318;
            vec3 light = normalize(vec3(cos(a), 1.2, sin(a)));
            col = s * (0.35 + 0.75 * max(dot(nrm, light), 0.0));
            break;
        }
        vec2 cellSize = (cellHi - cellLo) * 2.0 * halfSize;
        vec3 inv = 1.0 / (rd + vec3(1e-6));
        float tx = ((rd.x > 0.0 ? hi.x + gap.x * 2.0 * halfSize.x : lo.x - gap.x * 2.0 * halfSize.x) - ro.x) * inv.x;
        float tz = ((rd.z > 0.0 ? hi.z + gap.y * 2.0 * halfSize.y : lo.z - gap.y * 2.0 * halfSize.y) - ro.z) * inv.z;
        float next = min(tx, tz);
        t = max(next, t + min(cellSize.x, cellSize.y) * 0.05);
    }
    return vec4(col, 1.0);
}
)glsl", true));
}

}
