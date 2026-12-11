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

void appendCrazyEffectsC(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Vortex Funnel 3D", {"Twist", "Speed", "Depth", "Repeat", "Glow", "Beat Push"}, {0.5f, 0.4f, 0.5f, 0.3f, 0.4f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    float r = length(q);
    float a = atan(q.y, q.x);
    float push = paramAt(5) * exp(-fract(uBeat) * 4.0);
    float z = mix(0.2, 1.2, p.z) / max(r, 0.01);
    float twist = mix(0.0, 1.5, p.x);
    float rep = floor(mix(1.0, 4.0, p.w));
    vec2 suv = vec2(fract((a / 6.28318 + 0.5) * rep + z * twist * 0.1 + uTime * 0.05), fract(z * 0.25 - uTime * mix(0.0, 1.0, p.y) - push * 0.2));
    suv.x = abs(suv.x * 2.0 - 1.0);
    vec3 col = texture(uTex, suv).rgb;
    float fog = ss(0.0, 0.35, r);
    float rings = pow(0.5 + 0.5 * sin(z * 6.0 - uTime * 4.0), 20.0) * paramAt(4);
    col = col * fog + hc(0.6 + z * 0.02) * rings * fog * 0.8;
    col += hc(0.1) * exp(-r * 20.0) * paramAt(4);
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Luma Mesh 3D", {"Height", "Density", "Tilt", "Spin", "Glow", "Keep Image"}, {0.5f, 0.5f, 0.55f, 0.3f, 0.6f, 0.0f}, R"glsl(
float meshH(vec2 q, float hs) {
    vec2 suv = q + 0.5;
    if (suv.x < 0.0 || suv.y < 0.0 || suv.x > 1.0 || suv.y > 1.0) {
        return 0.0;
    }
    return luma(texture(uTex, suv).rgb) * hs;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float hs = mix(0.0, 0.35, p.x) * (1.0 + 0.3 * exp(-fract(uBeat) * 4.0));
    float tilt = mix(0.3, 1.3, p.z);
    vec3 ro = vec3(0.0, 1.3 * sin(tilt), -1.3 * cos(tilt));
    ro.xz *= rot(sin(uTime * mix(0.0, 0.8, p.w)) * 0.6);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.5 + rt * sp.x + up * sp.y);
    vec3 col = texture(uTex, uv).rgb * paramAt(5);
    if (rd.y < 0.0) {
        float d = (ro.y - hs) / -rd.y;
        bool hit = false;
        for (int i = 0; i < 60; ++i) {
            vec3 q = ro + rd * d;
            float h = q.y - meshH(q.xz, hs);
            if (h < 0.001) {
                hit = true;
                break;
            }
            d += max(h * 0.5, 0.004);
            if (q.y < -0.01) {
                break;
            }
        }
        if (hit) {
            vec3 q = ro + rd * d;
            float dens = mix(30.0, 140.0, p.y);
            vec2 gp = (q.xz + 0.5) * dens;
            vec2 gd = 0.5 - abs(fract(gp) - 0.5);
            vec2 gw = fwidth(gp) * 1.2 + 0.02;
            float line = max(1.0 - ss(0.0, gw.x, gd.x), 1.0 - ss(0.0, gw.y, gd.y));
            vec3 img = texture(uTex, clamp(q.xz + 0.5, 0.0, 1.0)).rgb;
            col = img * line * (0.5 + paramAt(4) * 2.0) + img * paramAt(5) * 0.6;
            col *= exp(-d * 0.3);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Tiny Planet", {"Zoom", "Spin", "Center", "Twist", "Beat Push"}, {0.5f, 0.3f, 0.5f, 0.0f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    float zoom = mix(0.6, 2.4, p.x) * (1.0 + paramAt(4) * 0.2 * exp(-fract(uBeat) * 4.0));
    float r = length(q) * zoom;
    float a = atan(q.y, q.x) + uTime * mix(0.0, 1.0, p.y);
    float y = 1.0 - clamp(atan(r) / 1.5708, 0.0, 1.0);
    y = mix(y, pow(y, 0.5 + p.z), 0.5);
    float x = fract(a / 6.28318 + 0.5 + r * p.w * 0.3);
    x = abs(x * 2.0 - 1.0);
    vec3 col = texture(uTex, vec2(x, clamp(1.0 - y, 0.0, 1.0))).rgb;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Droste Spiral", {"Zoom", "Speed", "Twist", "Repeat", "Rotation"}, {0.5f, 0.4f, 0.5f, 0.3f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0);
    float scale = mix(1.5, 4.0, p.x);
    float lr = log(max(length(q), 1e-4));
    float a = atan(q.y, q.x);
    float L = log(scale);
    float twist = mix(0.0, 1.0, p.z) * L / 6.28318;
    float rep = floor(mix(1.0, 3.0, p.w));
    vec2 lp = vec2(lr - twist * a * rep, a * rep + lr * twist * 6.0 * 0.0);
    lp.x = mod(lp.x - uTime * mix(0.0, 0.8, p.y) * L, L);
    float rr = exp(lp.x);
    float ang = a + paramAt(4) * uTime * 0.3;
    vec2 pp = vec2(cos(ang), sin(ang)) * rr / scale;
    vec2 suv = pp / vec2(uAspect, 1.0) + 0.5;
    suv = abs(fract(suv * 0.5 + 0.5) * 2.0 - 1.0);
    vec3 col = texture(uTex, suv).rgb;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Rain Glass", {"Drops", "Size", "Speed", "Refraction", "Fog", "Shine"}, {0.5f, 0.4f, 0.4f, 0.5f, 0.3f, 0.4f}, R"glsl(
vec3 drops(vec2 uv, float cells, float speed, float t) {
    vec2 grid = vec2(cells * uAspect, cells);
    vec2 g = uv * grid;
    g.y += t * speed;
    vec2 cell = floor(g);
    vec2 f = fract(g) - 0.5;
    float h = hash21(cell);
    vec2 c = (vec2(hash21(cell + 1.7), fract(h * 13.0 - t * speed * 0.7)) - 0.5) * 0.7;
    vec2 d = (f - c) * vec2(1.0, 0.75);
    float r = mix(0.12, 0.3, hash21(cell + 4.0));
    float m = ss(r, r * 0.6, length(d)) * step(0.3, h);
    float trail = ss(0.06, 0.0, abs(f.x - c.x)) * ss(c.y, c.y + 0.4, f.y) * step(0.3, h) * 0.4;
    return vec3(d / r, max(m, trail));
}

vec4 effect(vec2 uv, vec4 p) {
    float cells = mix(4.0, 18.0, p.x);
    vec3 d1 = drops(uv, cells, mix(0.1, 2.0, p.z), uTime);
    vec3 d2 = drops(uv * 1.7 + 3.1, cells * 1.3, mix(0.1, 2.0, p.z) * 0.7, uTime);
    vec3 dd = d1.z > d2.z ? d1 : d2;
    float mask = dd.z;
    vec2 offs = dd.xy * mix(0.0, 0.06, p.w) * mask;
    float fogAmt = paramAt(4);
    vec3 sharp = texture(uTex, clamp(uv - offs, 0.0, 1.0)).rgb;
    vec3 blur = vec3(0.0);
    for (int i = 0; i < 8; ++i) {
        float a = float(i) * 0.785;
        blur += texture(uTex, uv + vec2(cos(a), sin(a)) * 0.012).rgb;
    }
    blur /= 8.0;
    vec3 col = mix(mix(sharp, blur, fogAmt), sharp, mask);
    col += vec3(1.0) * pow(clamp(1.0 - length(dd.xy - vec2(-0.3, 0.3)), 0.0, 1.0), 8.0) * mask * paramAt(5);
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Anaglyph Depth 3D", {"Depth", "Offset", "Mono", "Beat Push", "Contrast"}, {0.5f, 0.5f, 0.0f, 0.3f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float push = paramAt(3) * exp(-fract(uBeat) * 4.0);
    float depth = (luma(texture(uTex, uv).rgb) - 0.5) * mix(0.0, 0.04, p.x) * (1.0 + push * 2.0) + (p.y - 0.5) * 0.02;
    vec3 l = texture(uTex, clamp(uv + vec2(depth, 0.0), 0.0, 1.0)).rgb;
    vec3 r = texture(uTex, clamp(uv - vec2(depth, 0.0), 0.0, 1.0)).rgb;
    float ml = luma(l);
    float mr = luma(r);
    vec3 col = mix(vec3(l.r, r.g, r.b), vec3(ml, mr, mr), p.z);
    col = (col - 0.5) * mix(0.8, 1.6, p.w) + 0.5;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Hex Bevel Pixels", {"Size", "Bevel", "Light Angle", "Gap", "Beat Flash"}, {0.65f, 0.5f, 0.3f, 0.2f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float size = mix(80.0, 12.0, p.x);
    vec2 q = (uv - 0.5) * vec2(uAspect, 1.0) * size;
    vec2 s = vec2(1.0, 1.7320508);
    vec2 h = s * 0.5;
    vec2 a = mod(q, s) - h;
    vec2 b = mod(q - h, s) - h;
    vec2 g = dot(a, a) < dot(b, b) ? a : b;
    vec2 id = q - g;
    vec2 suv = id / size / vec2(uAspect, 1.0) + 0.5;
    vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
    vec2 ag = abs(g);
    float hd = max(ag.x * 0.866 + ag.y * 0.5, ag.y);
    float gap = mix(0.42, 0.3, p.w);
    float inside = ss(0.5 - (0.5 - gap) * 0.2, gap + 0.06, hd);
    float bevelZone = ss(gap + 0.06, gap - 0.04 + p.y * 0.0, hd);
    float la = p.z * 6.28318;
    vec2 ld = vec2(cos(la), sin(la));
    float shade = 1.0 + dot(normalize(g + 1e-4), ld) * (1.0 - ss(0.0, 0.2, gap + 0.06 - hd)) * p.y * 0.8;
    float flash = paramAt(4) * exp(-fract(uBeat) * 6.0) * step(0.85, hash21(id + floor(uBeat)));
    vec3 col = img * shade * ss(0.5, gap + 0.02, hd) + flash * ss(0.5, gap, hd);
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Video Wall 3D", {"Cells", "Tilt", "Gap", "Flicker", "Hue Shift", "Beat Flash"}, {0.4f, 0.5f, 0.3f, 0.3f, 0.3f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float yaw = (p.y - 0.5) * 1.4 + sin(uTime * 0.3) * 0.2;
    float c = cos(yaw);
    float s = sin(yaw);
    float z = 1.0 + sp.x * s * 1.2;
    vec2 w = vec2(sp.x / max(c, 0.2), sp.y) * z;
    float n = floor(mix(2.0, 8.0, p.x));
    vec2 grid = vec2(n, n);
    vec2 wuv = w / vec2(uAspect, 1.0) * 1.05 + 0.5;
    vec3 col = vec3(0.0);
    if (wuv.x > 0.0 && wuv.x < 1.0 && wuv.y > 0.0 && wuv.y < 1.0) {
        vec2 cell = floor(wuv * grid);
        vec2 local = fract(wuv * grid);
        float gap = mix(0.01, 0.12, p.z);
        if (local.x > gap && local.y > gap && local.x < 1.0 - gap && local.y < 1.0 - gap) {
            vec2 inner = (local - gap) / (1.0 - 2.0 * gap);
            float mode = hash21(cell + floor(uTime * 0.5));
            vec2 suv = mode < 0.5 ? (cell + inner) / grid : inner;
            vec3 img = texture(uTex, suv).rgb;
            float hueMix = p.w * step(0.6, hash21(cell + 9.0));
            img = mix(img, img.brg, hueMix);
            float flick = 1.0 - paramAt(3) * step(0.92, hash21(cell + floor(uTime * 12.0)));
            float flash = paramAt(5) * exp(-fract(uBeat) * 5.0) * step(0.8, hash21(cell + floor(uBeat)));
            col = img * flick * (0.8 + 0.4 * local.y) + flash;
        } else {
            col = vec3(0.02);
        }
        col *= 0.6 + 0.4 * (1.0 - abs(s) * 0.5);
    }
    return vec4(col, 1.0);
}
)glsl", true));
}

}
