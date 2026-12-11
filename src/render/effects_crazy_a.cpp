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

void appendCrazyEffectsA(std::vector<EffectDef>& fx) {
    fx.push_back(wide("Neon Bloom", {"Threshold", "Radius", "Intensity", "Tint", "Saturation", "Streaks", "Beat Pulse"}, {0.45f, 0.5f, 0.6f, 0.0f, 0.6f, 0.2f, 0.4f}, R"glsl(
vec3 brightPart(vec2 q, float th) {
    vec3 c = texture(uTex, clamp(q, vec2(0.001), vec2(0.999))).rgb;
    float l = luma(c);
    return c * ss(th, th + 0.25, l);
}

vec4 effect(vec2 uv, vec4 p) {
    vec3 base = texture(uTex, uv).rgb;
    float th = mix(0.1, 0.9, p.x);
    float radius = mix(0.004, 0.06, p.y);
    vec3 acc = vec3(0.0);
    float wsum = 0.0;
    for (int ring = 1; ring <= 4; ++ring) {
        float fr = float(ring);
        float rr = radius * fr * fr * 0.35;
        for (int k = 0; k < 10; ++k) {
            float a = float(k) / 10.0 * 6.28318 + fr * 0.6;
            vec2 off = vec2(cos(a) / uAspect, sin(a)) * rr;
            float w = 1.0 / fr;
            acc += brightPart(uv + off, th) * w;
            wsum += w;
        }
    }
    vec3 bloom = acc / wsum;
    float streak = paramAt(5);
    if (streak > 0.01) {
        vec3 s = vec3(0.0);
        for (int k = -8; k <= 8; ++k) {
            float fk = float(k);
            s += brightPart(uv + vec2(fk * radius * 0.9 / uAspect, 0.0), th) * exp(-abs(fk) * 0.25);
        }
        bloom += s / 6.0 * streak;
    }
    vec3 tinted = mix(bloom, luma(bloom) * hc(p.w), p.w > 0.001 ? 0.7 : 0.0);
    tinted = mix(vec3(luma(tinted)), tinted, 0.4 + paramAt(4) * 1.2);
    float pulse = 1.0 + paramAt(6) * 1.5 * exp(-fract(uBeat) * 5.0);
    vec3 col = base + tinted * p.z * 3.0 * pulse;
    return vec4(col, 1.0);
}
)glsl", false));

    fx.push_back(wide("Cube Screen 3D", {"Size", "Speed", "Tilt", "Distance", "Glow", "Beat Kick", "Backdrop"}, {0.5f, 0.4f, 0.4f, 0.5f, 0.5f, 0.4f, 0.25f}, R"glsl(
vec2 boxHit(vec3 ro, vec3 rd, vec3 b, out vec3 n) {
    vec3 m = 1.0 / rd;
    vec3 k = abs(m) * b;
    vec3 t1 = -m * ro - k;
    vec3 t2 = -m * ro + k;
    float tN = max(max(t1.x, t1.y), t1.z);
    float tF = min(min(t2.x, t2.y), t2.z);
    n = -sign(rd) * step(t1.yzx, t1.xyz) * step(t1.zxy, t1.xyz);
    return vec2(tN, tF);
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float kick = paramAt(5) * exp(-fract(uBeat) * 5.0);
    float size = mix(0.2, 0.6, p.x) * (1.0 + kick * 0.15);
    vec3 ro = vec3(0.0, 0.0, -mix(1.4, 3.5, p.w));
    vec3 rd = normalize(vec3(sp, 1.2));
    float t = uTime * mix(0.0, 1.5, p.y);
    mat2 ry = rot(t);
    mat2 rx = rot(t * 0.6 + (p.z - 0.5) * 2.0);
    vec3 o = ro;
    vec3 d = rd;
    o.xz = ry * o.xz;
    d.xz = ry * d.xz;
    o.yz = rx * o.yz;
    d.yz = rx * d.yz;
    vec3 n;
    vec2 h = boxHit(o, d, vec3(size), n);
    vec3 bg = texture(uTex, uv).rgb * paramAt(6);
    vec3 col = bg;
    if (h.x < h.y && h.y > 0.0) {
        vec3 q = o + d * h.x;
        vec2 fuv = abs(n.x) > 0.5 ? q.zy : (abs(n.y) > 0.5 ? q.xz : q.xy);
        fuv = fuv / (2.0 * size) + 0.5;
        if (n.x < 0.0 || n.z > 0.0) {
            fuv.x = 1.0 - fuv.x;
        }
        vec3 img = texture(uTex, clamp(fuv, 0.0, 1.0)).rgb;
        vec2 e = abs(fuv - 0.5) * 2.0;
        float edge = ss(0.9, 1.0, max(e.x, e.y));
        float shade = 0.55 + 0.45 * abs(dot(n, normalize(vec3(0.3, 0.8, -0.5))));
        col = img * shade + hc(uTime * 0.05) * edge * p.z * 0.0 + vec3(1.0) * edge * mix(0.0, 1.5, paramAt(4));
    }
    float r = length(sp);
    col += luma(bg) * 0.0 + vec3(0.0) * r;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Sphere Screen 3D", {"Size", "Speed", "Tilt", "Glow", "Backdrop", "Beat Push"}, {0.5f, 0.35f, 0.4f, 0.5f, 0.2f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float push = paramAt(5) * exp(-fract(uBeat) * 5.0);
    float R = mix(0.2, 0.55, p.x) * (1.0 + push * 0.12);
    vec3 bg = texture(uTex, uv).rgb * paramAt(4);
    vec3 col = bg;
    float d2 = dot(sp, sp) / (R * R);
    if (d2 < 1.0) {
        vec3 n = vec3(sp / R, -sqrt(1.0 - d2));
        vec3 q = n;
        q.yz *= rot((p.z - 0.5) * 1.5);
        q.xz *= rot(uTime * mix(0.0, 1.5, p.y));
        vec2 suv = vec2(atan(q.x, -q.z) / 6.28318 + 0.5, asin(clamp(q.y, -1.0, 1.0)) / 3.14159 + 0.5);
        suv.x = fract(suv.x * 2.0);
        vec3 img = texture(uTex, suv).rgb;
        float light = 0.35 + 0.65 * clamp(dot(n, normalize(vec3(-0.4, 0.5, -0.8))), 0.0, 1.0);
        float rim = pow(1.0 - abs(n.z), 3.0);
        col = img * light + hc(0.55) * rim * p.w * 1.5;
        col += vec3(1.0) * pow(clamp(dot(reflect(vec3(0.0, 0.0, 1.0), n), normalize(vec3(-0.4, 0.5, -0.8))), 0.0, 1.0), 40.0) * 0.6;
    }
    float halo = exp(-max(sqrt(d2) - 1.0, 0.0) * 10.0) * step(1.0, d2);
    col += hc(0.55) * halo * p.w * 0.6;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Voxel City 3D", {"Height", "Size", "Tilt", "Rotation", "Glow", "Beat Push"}, {0.5f, 0.4f, 0.55f, 0.3f, 0.5f, 0.4f}, R"glsl(
float cellHeight(vec2 cell, float cs, float hs) {
    vec2 suv = (cell + 0.5) * cs + 0.5;
    if (suv.x < 0.0 || suv.y < 0.0 || suv.x > 1.0 || suv.y > 1.0) {
        return -1.0;
    }
    return luma(texture(uTex, suv).rgb) * hs;
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float cs = mix(0.01, 0.06, p.y);
    float push = paramAt(5) * exp(-fract(uBeat) * 5.0);
    float hs = mix(0.02, 0.4, p.x) * (1.0 + push * 0.6);
    float tilt = mix(0.2, 1.2, p.z);
    vec3 ro = vec3(0.0, 1.4 * sin(tilt), -1.4 * cos(tilt));
    ro.xz *= rot(uTime * mix(0.0, 0.4, p.w) + 0.3);
    vec3 fw = normalize(-ro);
    vec3 rt = normalize(cross(vec3(0.0, 1.0, 0.0), fw));
    vec3 up = cross(fw, rt);
    vec3 rd = normalize(fw * 1.6 + rt * sp.x + up * sp.y);
    vec3 col = vec3(0.0);
    if (rd.y < 0.0) {
        float tTop = (ro.y - hs) / -rd.y;
        vec3 pos = ro + rd * max(tTop, 0.0);
        vec2 cell = floor(pos.xz / cs);
        vec2 stepDir = sign(rd.xz);
        vec2 delta = abs(cs / rd.xz);
        vec2 next = ((cell + max(stepDir, 0.0)) * cs - pos.xz) / rd.xz;
        float t = max(tTop, 0.0);
        bool hit = false;
        vec3 n = vec3(0.0, 1.0, 0.0);
        for (int i = 0; i < 120; ++i) {
            float h = cellHeight(cell, cs, hs);
            vec3 q = ro + rd * t;
            if (h >= 0.0 && q.y <= h + 0.0001) {
                hit = true;
                break;
            }
            if (next.x < next.y) {
                float tn = t + next.x;
                float yAt = ro.y + rd.y * tn;
                vec2 nc = cell + vec2(stepDir.x, 0.0);
                float nh = cellHeight(nc, cs, hs);
                t = tn;
                next.y -= next.x;
                next.x = delta.x;
                cell = nc;
                n = vec3(-stepDir.x, 0.0, 0.0);
                if (nh >= 0.0 && yAt <= nh) {
                    hit = true;
                    break;
                }
            } else {
                float tn = t + next.y;
                float yAt = ro.y + rd.y * tn;
                vec2 nc = cell + vec2(0.0, stepDir.y);
                float nh = cellHeight(nc, cs, hs);
                t = tn;
                next.x -= next.y;
                next.y = delta.y;
                cell = nc;
                n = vec3(0.0, 0.0, -stepDir.y);
                if (nh >= 0.0 && yAt <= nh) {
                    hit = true;
                    break;
                }
            }
            if (ro.y + rd.y * t < 0.0) {
                break;
            }
        }
        if (hit) {
            vec3 q = ro + rd * t;
            float h = cellHeight(cell, cs, hs);
            if (q.y > h - 0.0005) {
                n = vec3(0.0, 1.0, 0.0);
            }
            vec3 img = texture(uTex, clamp((cell + 0.5) * cs + 0.5, 0.0, 1.0)).rgb;
            float shade = n.y > 0.5 ? 1.0 : 0.45 + 0.25 * abs(n.x);
            vec2 local = fract(q.xz / cs);
            float edge = ss(0.08, 0.0, min(min(local.x, 1.0 - local.x), min(local.y, 1.0 - local.y))) * step(0.5, n.y);
            col = img * shade + img * edge * paramAt(4) * 1.5;
            col *= exp(-t * 0.3);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Flip Tiles 3D", {"Cells", "Rotation", "Speed", "Spread", "Beat Flash", "Depth"}, {0.4f, 1.0f, 0.4f, 0.5f, 0.4f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    float n = floor(mix(4.0, 24.0, p.x));
    vec2 grid = vec2(n * uAspect, n);
    vec2 cell = floor(uv * grid);
    vec2 local = fract(uv * grid) - 0.5;
    float dist = length(cell / grid - 0.5);
    float phase = uTime * mix(0.2, 2.0, p.z) - dist * mix(0.0, 12.0, p.w) + hash21(cell) * 0.5;
    float ang = (0.5 - 0.5 * cos(phase)) * 3.14159 * p.y;
    float c = cos(ang);
    float persp = 1.0 + paramAt(5) * 0.6 * sin(ang) * local.y;
    float x = local.x;
    float y = local.y / max(abs(c), 0.001) * persp;
    vec3 col = vec3(0.0);
    if (abs(y) <= 0.5) {
        vec2 suv = (cell + vec2(x, c > 0.0 ? y : -y) + 0.5) / grid;
        vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
        float shade = 0.4 + 0.6 * abs(c);
        float back = step(c, 0.0);
        img = mix(img, vec3(luma(img)) * hc(uTime * 0.05 + hash21(cell)), back * 0.7);
        float flash = paramAt(4) * exp(-fract(uBeat) * 6.0) * step(0.7, hash21(cell + floor(uBeat)));
        col = img * shade + flash;
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Cloth Wave 3D", {"Amount", "Frequency", "Speed", "Light", "Tilt", "Beat Push"}, {0.5f, 0.4f, 0.4f, 0.6f, 0.4f, 0.3f}, R"glsl(
float clothH(vec2 q, vec4 p) {
    float t = uTime * mix(0.3, 3.0, p.z);
    float f = mix(3.0, 14.0, p.y);
    float push = paramAt(5) * exp(-fract(uBeat) * 4.0);
    return (sin(q.x * f - t) * 0.6 + sin((q.x * 0.7 + q.y) * f * 0.8 - t * 1.3) * 0.4) * (0.3 + q.x) * p.x * 0.16 * (1.0 + push * 2.0);
}

vec4 effect(vec2 uv, vec4 p) {
    vec2 q = uv;
    float tilt = (p.w - 0.5) * 0.6;
    q.y = (q.y - 0.5) * (1.0 + tilt * (q.x - 0.5)) + 0.5;
    float h = clothH(q, p);
    vec2 e = vec2(0.003, 0.0);
    float hx = clothH(q + e.xy, p) - clothH(q - e.xy, p);
    float hy = clothH(q + e.yx, p) - clothH(q - e.yx, p);
    vec3 n = normalize(vec3(-hx / 0.006 * 2.0, -hy / 0.006 * 2.0, 1.0));
    vec2 suv = q + vec2(0.0, h);
    vec3 img = texture(uTex, clamp(suv, 0.0, 1.0)).rgb;
    vec3 l = normalize(vec3(-0.5, 0.6, 0.8));
    float dif = clamp(dot(n, l), 0.0, 1.0);
    float sp = pow(clamp(dot(reflect(-l, n), vec3(0.0, 0.0, 1.0)), 0.0, 1.0), 30.0);
    vec3 col = img * mix(1.0, 0.3 + dif * 1.0, p.w > -1.0 ? paramAt(3) : 0.0) + sp * paramAt(3) * 0.6;
    float outside = step(1.0, suv.y) + step(suv.y, 0.0);
    col *= 1.0 - outside;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Screen Tunnel 3D", {"Speed", "Size", "Gap", "Glow", "Fog", "Twist"}, {0.4f, 0.5f, 0.3f, 0.5f, 0.5f, 0.2f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0) * 2.0;
    sp *= rot(uTime * (paramAt(5) - 0.0) * 0.5);
    vec2 a = abs(sp);
    float wall = max(a.x / uAspect, a.y);
    float z = 1.0 / max(wall, 0.02);
    float travel = uTime * mix(0.2, 3.0, p.x);
    vec2 face;
    if (a.x / uAspect > a.y) {
        face = vec2(z + travel, sp.y * z);
    } else {
        face = vec2(sp.x * z / uAspect + 7.3, z + travel);
        face = face.yx;
    }
    float tile = mix(0.6, 2.5, p.y);
    vec2 cell = floor(face / tile);
    vec2 f = fract(face / tile);
    float gap = mix(0.02, 0.2, p.z);
    vec2 inner = (f - gap) / (1.0 - 2.0 * gap);
    vec3 col = vec3(0.0);
    if (inner.x > 0.0 && inner.y > 0.0 && inner.x < 1.0 && inner.y < 1.0) {
        vec3 img = texture(uTex, vec2(inner.x, 1.0 - inner.y)).rgb;
        float flick = 0.8 + 0.2 * step(0.5, hash21(cell + floor(uTime * 8.0)));
        col = img * flick;
    } else {
        col = hc(0.6 + cell.x * 0.05) * p.w * 0.6 * (0.5 + 0.5 * exp(-fract(uBeat) * 4.0));
    }
    col *= exp(-z * mix(0.02, 0.4, paramAt(4)));
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Hologram Stage 3D", {"Hue", "Scan Lines", "Flicker", "Tilt", "Glow", "Jitter"}, {0.52f, 0.6f, 0.3f, 0.45f, 0.6f, 0.3f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float tilt = mix(0.0, 0.8, p.w);
    float y = sp.y + 0.15;
    float persp = 1.0 + y * tilt;
    vec2 q = vec2(sp.x / persp, y / (1.0 - tilt * 0.3));
    float jitter = (hash21(vec2(floor(q.y * 60.0), floor(uTime * 20.0))) - 0.5) * 0.02 * paramAt(5) * step(0.85, hash21(vec2(floor(uTime * 8.0), 3.0)));
    vec2 suv = vec2(q.x * 0.9 + 0.5 + jitter, q.y * 1.2 + 0.45);
    vec3 col = vec3(0.0);
    vec3 tint = hc(p.x);
    if (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0) {
        vec3 img = texture(uTex, suv).rgb;
        float l = luma(img);
        float scan = mix(1.0, 0.55 + 0.45 * sin(suv.y * 320.0 - uTime * 6.0), p.y);
        float flick = 1.0 - p.z * 0.5 * step(0.8, hash21(vec2(floor(uTime * 15.0), 1.0)));
        float edgeFade = ss(0.0, 0.08, suv.x) * ss(1.0, 0.92, suv.x) * ss(0.0, 0.1, suv.y);
        col = tint * (l * 1.4 + 0.05) * scan * flick * edgeFade;
        col += tint * pow(l, 3.0) * 0.8 * edgeFade;
    }
    float cone = ss(0.6, 0.0, abs(sp.x) - (sp.y + 0.45) * 0.4) * step(-0.45, sp.y) * step(sp.y, 0.35) * 0.12;
    col += tint * cone * p.w * paramAt(4);
    float pad = ss(0.02, 0.0, abs(length((sp - vec2(0.0, -0.42)) * vec2(1.0, 4.0)) - 0.25));
    col += tint * pad * paramAt(4) * 1.2;
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Point Cloud 3D", {"Density", "Depth", "Spin", "Tilt", "Size", "Beat Push", "Glow"}, {0.5f, 0.5f, 0.35f, 0.45f, 0.4f, 0.4f, 0.5f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    float n = floor(mix(40.0, 120.0, p.x));
    float depth = mix(0.0, 0.6, p.y) * (1.0 + paramAt(5) * exp(-fract(uBeat) * 4.0));
    float yaw = sin(uTime * mix(0.0, 1.2, p.z)) * 0.55;
    float pitch = (p.w - 0.5) * 0.8;
    mat2 ry = rot(yaw);
    mat2 rx = rot(pitch);
    vec3 col = vec3(0.0);
    vec2 guess = sp;
    guess.x /= max(cos(yaw), 0.3);
    guess.y /= max(cos(pitch), 0.3);
    vec2 g = (guess / vec2(uAspect, 1.0) + 0.5) * n;
    float size = mix(0.15, 0.5, paramAt(4)) / n;
    for (int y = -3; y <= 3; ++y) {
        for (int x = -3; x <= 3; ++x) {
            vec2 cell = floor(g) + vec2(float(x), float(y));
            vec2 suv = (cell + 0.5) / n;
            if (suv.x < 0.0 || suv.y < 0.0 || suv.x > 1.0 || suv.y > 1.0) {
                continue;
            }
            vec3 img = texture(uTex, suv).rgb;
            float z = (luma(img) - 0.5) * depth;
            vec3 pos = vec3((suv - 0.5) * vec2(uAspect, 1.0), -z);
            pos.xz = ry * pos.xz;
            pos.yz = rx * pos.yz;
            float pz = 1.6 + pos.z;
            vec2 proj = pos.xy / pz * 1.6;
            float d = length(sp - proj);
            float dot0 = ss(size, size * 0.3, d);
            col += img * dot0 * 1.3 + img * paramAt(6) * 0.0008 / (d * d * n * 0.5 + 0.0008);
        }
    }
    return vec4(col, 1.0);
}
)glsl", true));

    fx.push_back(wide("Mirror Ball 3D", {"Size", "Facets", "Spin", "Spots", "Shine", "Beat Flash"}, {0.45f, 0.5f, 0.4f, 0.6f, 0.5f, 0.4f}, R"glsl(
vec4 effect(vec2 uv, vec4 p) {
    vec2 sp = (uv - 0.5) * vec2(uAspect, 1.0);
    vec3 base = texture(uTex, uv).rgb;
    float R = mix(0.15, 0.45, p.x);
    float facets = floor(mix(10.0, 40.0, p.y));
    float spin = uTime * mix(0.0, 1.5, p.z);
    vec3 col = base * 0.35;
    float flash = paramAt(5) * exp(-fract(uBeat) * 5.0);
    for (int i = 0; i < 40; ++i) {
        float fi = float(i);
        float a = hash21(vec2(fi, 1.0)) * 6.28318 + spin * 0.5;
        float e = (hash21(vec2(fi, 2.0)) - 0.5) * 2.4;
        vec2 spot = vec2(cos(a) * 1.4, e) * vec2(uAspect * 0.5, 0.5);
        float vis = step(0.0, sin(a));
        float d = length(sp - spot);
        vec3 c = texture(uTex, fract(vec2(hash21(vec2(fi, 3.0)), hash21(vec2(fi, 4.0))))).rgb + 0.3;
        col += c * p.w * 0.0012 / (d * d + 0.0004) * vis * (0.6 + flash);
    }
    float d2 = dot(sp, sp) / (R * R);
    if (d2 < 1.0) {
        vec3 n = vec3(sp / R, -sqrt(1.0 - d2));
        vec3 q = n;
        q.xz *= rot(spin);
        vec2 sph = vec2(atan(q.x, -q.z), asin(clamp(q.y, -1.0, 1.0)));
        vec2 grid = floor(sph * facets / 3.14159);
        vec2 local = fract(sph * facets / 3.14159);
        vec2 centerSph = (grid + 0.5) * 3.14159 / facets;
        vec3 fn = vec3(sin(centerSph.x) * cos(centerSph.y), sin(centerSph.y), -cos(centerSph.x) * cos(centerSph.y));
        fn.xz *= rot(-spin);
        vec3 r = reflect(vec3(0.0, 0.0, 1.0), fn);
        vec2 ruv = clamp(r.xy * 0.5 + 0.5, 0.0, 1.0);
        vec3 refl = texture(uTex, ruv).rgb;
        float gap = ss(0.0, 0.1, min(min(local.x, 1.0 - local.x), min(local.y, 1.0 - local.y)));
        float glint = step(0.93, hash21(grid + floor(uTime * 6.0))) * paramAt(4) * 2.0;
        col = (refl * 1.2 + glint + flash * 0.5) * gap + vec3(0.02);
    }
    return vec4(col, 1.0);
}
)glsl", true));
}

}
